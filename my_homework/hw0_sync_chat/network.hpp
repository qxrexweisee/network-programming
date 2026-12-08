#pragma once

#include <string>
#include <stdexcept>
#include <cstdint>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
constexpr socket_t invalid_socket = INVALID_SOCKET;
using socket_length_t = int;
class NetworkRuntime {
public:
    NetworkRuntime() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("WSAStartup failed");
    }
    ~NetworkRuntime() { WSACleanup(); }
    NetworkRuntime(const NetworkRuntime&) = delete;
    NetworkRuntime& operator=(const NetworkRuntime&) = delete;
};
inline void close_socket(socket_t s) { if (s != invalid_socket) closesocket(s); }
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t invalid_socket = -1;
using socket_length_t = socklen_t;
class NetworkRuntime {};
inline void close_socket(socket_t s) { if (s != invalid_socket) close(s); }
#endif

inline bool send_line(socket_t s, const std::string& line) {
    const std::string data = line + "\n";
    std::size_t offset = 0;
    while (offset < data.size()) {
#ifdef _WIN32
        const int n = send(s, data.data() + offset, static_cast<int>(data.size() - offset), 0);
#else
        const auto n = send(s, data.data() + offset, data.size() - offset, MSG_NOSIGNAL);
#endif
        if (n <= 0) return false;
        offset += static_cast<std::size_t>(n);
    }
    return true;
}

inline bool receive_line(socket_t s, std::string& line) {
    line.clear();
    char ch{};
    while (true) {
#ifdef _WIN32
        const int n = recv(s, &ch, 1, 0);
#else
        const auto n = recv(s, &ch, 1, 0);
#endif
        if (n <= 0) return false;
        if (ch == '\n') return true;
        if (ch != '\r') line.push_back(ch);
        if (line.size() > 64 * 1024) return false;
    }
}

inline socket_t connect_loopback(std::uint16_t port) {
    socket_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == invalid_socket) return invalid_socket;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        close_socket(s);
        return invalid_socket;
    }
    return s;
}
