#pragma once
#include <string>
#include <cstdint>
#include <stdexcept>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
using address_size_t = int;
constexpr socket_t invalid_socket = INVALID_SOCKET;
class NetInit {
public:
    NetInit() { WSADATA d{}; if (WSAStartup(MAKEWORD(2,2), &d) != 0) throw std::runtime_error("WSAStartup failed"); }
    ~NetInit() { WSACleanup(); }
};
inline void closeSocket(socket_t s) { if (s != invalid_socket) closesocket(s); }
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
using socket_t = int;
using address_size_t = socklen_t;
constexpr socket_t invalid_socket = -1;
struct NetInit {};
inline void closeSocket(socket_t s) { if (s != invalid_socket) close(s); }
#endif

inline constexpr std::uint16_t SERVER_PORT = 12350;
inline bool sameAddress(const sockaddr_in& a, const sockaddr_in& b) {
    return a.sin_family == b.sin_family && a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}
inline bool sendPacket(socket_t s, const sockaddr_in& to, const std::string& message) {
    if (message.size() > 1024) return false;
    const auto n = sendto(s, message.data(), static_cast<int>(message.size()), 0,
                          reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    return n == static_cast<int>(message.size());
}
inline bool receivePacket(socket_t s, sockaddr_in& from, std::string& message) {
    char buffer[2048];
    address_size_t length = sizeof(from);
    const auto n = recvfrom(s, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&from), &length);
    if (n <= 0 || n > 1024) return false;
    message.assign(buffer, static_cast<std::size_t>(n));
    return true;
}
