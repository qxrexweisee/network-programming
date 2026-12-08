#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
using socket_length_t = int;
constexpr socket_t invalid_socket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using socket_t = int;
using socket_length_t = socklen_t;
constexpr socket_t invalid_socket = -1;
#endif

#ifndef FILES_PATH
#define FILES_PATH "files"
#endif

namespace fs = std::filesystem;
constexpr std::uint16_t SERVER_PORT = 6969;
constexpr std::size_t BLOCK_SIZE = 512;
constexpr int MAX_RETRIES = 5;
enum Opcode : std::uint16_t { RRQ = 1, WRQ = 2, DATA = 3, ACK = 4, ERROR_PACKET = 5 };

class NetworkRuntime {
public:
#ifdef _WIN32
    NetworkRuntime() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed");
    }
    ~NetworkRuntime() { WSACleanup(); }
#else
    NetworkRuntime() = default;
#endif
};

void close_socket(socket_t s) {
#ifdef _WIN32
    if (s != invalid_socket) closesocket(s);
#else
    if (s != invalid_socket) close(s);
#endif
}

bool same_client(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_family == b.sin_family && a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

bool send_packet(socket_t s, const sockaddr_in& to, const std::uint8_t* data, std::size_t size) {
#ifdef _WIN32
    const int n = sendto(s, reinterpret_cast<const char*>(data), static_cast<int>(size), 0,
                         reinterpret_cast<const sockaddr*>(&to), sizeof(to));
#else
    const auto n = sendto(s, data, size, 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
#endif
    return n == static_cast<decltype(n)>(size);
}

bool receive_packet(socket_t s, sockaddr_in& from, std::vector<std::uint8_t>& data) {
    std::array<std::uint8_t, 4 + BLOCK_SIZE + 1> buffer{};
    socket_length_t length = sizeof(from);
#ifdef _WIN32
    const int n = recvfrom(s, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0,
                           reinterpret_cast<sockaddr*>(&from), &length);
#else
    const auto n = recvfrom(s, buffer.data(), buffer.size(), 0, reinterpret_cast<sockaddr*>(&from), &length);
#endif
    if (n < 0) return false;
    data.assign(buffer.begin(), buffer.begin() + n);
    return true;
}

std::uint16_t read_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}
void put_u16(std::uint8_t* p, std::uint16_t value) {
    p[0] = static_cast<std::uint8_t>(value >> 8);
    p[1] = static_cast<std::uint8_t>(value & 0xff);
}
bool send_ack(socket_t s, const sockaddr_in& client, std::uint16_t block) {
    std::uint8_t packet[4]{};
    put_u16(packet, ACK);
    put_u16(packet + 2, block);
    return send_packet(s, client, packet, sizeof(packet));
}
void send_error(socket_t s, const sockaddr_in& client, std::uint16_t code, const std::string& message) {
    std::vector<std::uint8_t> packet(4 + message.size() + 1);
    put_u16(packet.data(), ERROR_PACKET);
    put_u16(packet.data() + 2, code);
    std::copy(message.begin(), message.end(), packet.begin() + 4);
    packet.back() = 0;
    send_packet(s, client, packet.data(), packet.size());
}

bool valid_filename(const std::string& name) {
    return !name.empty() && name != "." && name != ".." &&
           name.find_first_of("/\\:") == std::string::npos &&
           name.find('\0') == std::string::npos;
}
bool parse_request(const std::vector<std::uint8_t>& packet, std::string& filename) {
    if (packet.size() < 4) return false;
    const auto* begin = reinterpret_cast<const char*>(packet.data() + 2);
    const auto* end = reinterpret_cast<const char*>(packet.data() + packet.size());
    const auto* zero = std::find(begin, end, '\0');
    if (zero == end || zero + 1 == end) return false;
    const auto* mode_end = std::find(zero + 1, end, '\0');
    if (mode_end == end || mode_end + 1 != end) return false;
    std::string mode(zero + 1, mode_end);
    std::transform(mode.begin(), mode.end(), mode.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    filename.assign(begin, zero);
    return mode == "octet" && valid_filename(filename);
}

fs::path choose_destination(const std::string& filename) {
    fs::create_directories(FILES_PATH);
    const fs::path original = fs::path(FILES_PATH) / filename;
    fs::path candidate = original;
    for (unsigned suffix = 1; fs::exists(candidate); ++suffix) {
        candidate = original.parent_path() /
            (original.stem().string() + "_" + std::to_string(suffix) + original.extension().string());
    }
    return candidate;
}

bool wait_for_packet(socket_t s, sockaddr_in& sender, std::vector<std::uint8_t>& packet) {
    for (int attempt = 0; attempt < MAX_RETRIES; ++attempt) {
        if (receive_packet(s, sender, packet)) return true;
    }
    return false;
}

void handle_wrq(socket_t s, const sockaddr_in& client, const std::string& filename) {
    fs::path destination;
    try { destination = choose_destination(filename); }
    catch (...) { send_error(s, client, 2, "Cannot create destination directory"); return; }

    std::ofstream output(destination, std::ios::binary);
    if (!output) { send_error(s, client, 2, "Cannot open destination file"); return; }

    std::uint16_t expected = 1;
    int retries = 0;
    if (!send_ack(s, client, 0)) return;

    while (retries < MAX_RETRIES) {
        sockaddr_in sender{};
        std::vector<std::uint8_t> packet;
        if (!receive_packet(s, sender, packet)) {
            ++retries;
            send_ack(s, client, static_cast<std::uint16_t>(expected - 1));
            continue;
        }
        if (!same_client(client, sender)) {
            send_error(s, sender, 5, "Unknown transfer ID");
            continue;
        }
        if (packet.size() < 4) { ++retries; continue; }
        const auto opcode = read_u16(packet.data());
        const auto block = read_u16(packet.data() + 2);
        if (opcode == ERROR_PACKET) break;
        if (opcode != DATA) { ++retries; continue; }
        if (block == static_cast<std::uint16_t>(expected - 1)) {
            send_ack(s, client, block); // duplicate block: ACK again, do not write twice
            continue;
        }
        if (block != expected) {
            send_ack(s, client, static_cast<std::uint16_t>(expected - 1));
            ++retries;
            continue;
        }

        const std::size_t payload_size = packet.size() - 4;
        output.write(reinterpret_cast<const char*>(packet.data() + 4),
                     static_cast<std::streamsize>(payload_size));
        if (!output) {
            send_error(s, client, 3, "Disk write failed");
            output.close();
            std::error_code ec;
            fs::remove(destination, ec);
            return;
        }
        retries = 0;
        if (!send_ack(s, client, block)) break;
        if (payload_size < BLOCK_SIZE) {
            output.close();
            std::cout << "WRQ saved " << destination << " (" << fs::file_size(destination) << " bytes)\n";
            return;
        }
        ++expected;
    }
    output.close();
    std::error_code ec;
    fs::remove(destination, ec);
    std::cerr << "WRQ timed out; partial file removed\n";
}

void handle_rrq(socket_t s, const sockaddr_in& client, const std::string& filename) {
    const fs::path path = fs::path(FILES_PATH) / filename;
    std::ifstream input(path, std::ios::binary);
    if (!input) { send_error(s, client, 1, "File not found"); return; }

    std::uint16_t block = 1;
    while (true) {
        std::array<std::uint8_t, 4 + BLOCK_SIZE> data{};
        input.read(reinterpret_cast<char*>(data.data() + 4), BLOCK_SIZE);
        const auto count = static_cast<std::size_t>(input.gcount());
        put_u16(data.data(), DATA);
        put_u16(data.data() + 2, block);
        const std::size_t packet_size = 4 + count;

        bool acknowledged = false;
        for (int attempt = 0; attempt < MAX_RETRIES && !acknowledged; ++attempt) {
            if (!send_packet(s, client, data.data(), packet_size)) continue;
            sockaddr_in sender{};
            std::vector<std::uint8_t> reply;
            if (!receive_packet(s, sender, reply)) continue;
            if (!same_client(client, sender) || reply.size() != 4) continue;
            if (read_u16(reply.data()) == ACK && read_u16(reply.data() + 2) == block)
                acknowledged = true;
        }
        if (!acknowledged) {
            std::cerr << "RRQ timed out for " << filename << '\n';
            return;
        }
        if (count < BLOCK_SIZE) {
            std::cout << "RRQ sent " << filename << '\n';
            return;
        }
        ++block;
    }
}

int main() {
    try {
        NetworkRuntime runtime;
        socket_t server = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (server == invalid_socket) throw std::runtime_error("socket() failed");

#ifdef _WIN32
        DWORD timeout = 1000;
        setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
#else
        timeval timeout{}; timeout.tv_sec = 1;
        setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
#endif
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(SERVER_PORT);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            close_socket(server);
            throw std::runtime_error("bind() failed on 127.0.0.1:6969");
        }

        fs::create_directories(FILES_PATH);
        std::cout << "TFTP server listening on 127.0.0.1:" << SERVER_PORT
                  << ", root: " << fs::absolute(FILES_PATH) << '\n';

        while (true) {
            sockaddr_in client{};
            std::vector<std::uint8_t> request;
            if (!receive_packet(server, client, request)) continue;
            if (request.size() < 2) continue;
            const auto opcode = read_u16(request.data());
            if (opcode != RRQ && opcode != WRQ) {
                send_error(server, client, 4, "Illegal TFTP operation");
                continue;
            }
            std::string filename;
            if (!parse_request(request, filename)) {
                send_error(server, client, 4, "Use a simple filename and octet mode");
                continue;
            }
            if (opcode == WRQ) {
                std::cout << "WRQ " << filename << " from " << inet_ntoa(client.sin_addr) << '\n';
                handle_wrq(server, client, filename);
            } else {
                std::cout << "RRQ " << filename << " from " << inet_ntoa(client.sin_addr) << '\n';
                handle_rrq(server, client, filename);
            }
        }
        close_socket(server);
    } catch (const std::exception& e) {
        std::cerr << "TFTP server error: " << e.what() << '\n';
        return 1;
    }
}
