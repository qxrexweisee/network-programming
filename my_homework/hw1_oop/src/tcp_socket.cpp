#include "tcp_socket.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mutex>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
#ifdef _WIN32
using NativeSocket = SOCKET;
constexpr NativeSocket invalidSocket = INVALID_SOCKET;
class SocketRuntime {
public:
    SocketRuntime() {
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0) throw std::system_error(result, std::system_category(), "WSAStartup");
    }
    ~SocketRuntime() { WSACleanup(); }
};
void ensureRuntime() { static SocketRuntime runtime; (void)runtime; }
int lastSocketError() { return WSAGetLastError(); }
void closeNative(NativeSocket socket) noexcept { if (socket != invalidSocket) closesocket(socket); }
#else
using NativeSocket = int;
constexpr NativeSocket invalidSocket = -1;
void ensureRuntime() noexcept {}
int lastSocketError() { return errno; }
void closeNative(NativeSocket socket) noexcept { if (socket != invalidSocket) ::close(socket); }
#endif

NativeSocket toNative(std::intptr_t handle) noexcept { return static_cast<NativeSocket>(handle); }
std::intptr_t toStored(NativeSocket socket) noexcept { return static_cast<std::intptr_t>(socket); }
[[noreturn]] void throwSocketError(const char* operation) {
#ifdef _WIN32
    throw std::system_error(lastSocketError(), std::system_category(), operation);
#else
    throw std::system_error(lastSocketError(), std::generic_category(), operation);
#endif
}

sockaddr_in makeAddress(const std::string& address, std::uint16_t port) {
    sockaddr_in result{};
    result.sin_family = AF_INET;
    result.sin_port = htons(port);
    if (address.empty() || address == "0.0.0.0") {
        result.sin_addr.s_addr = htonl(INADDR_ANY);
    } else if (inet_pton(AF_INET, address.c_str(), &result.sin_addr) != 1) {
        throw std::invalid_argument("Invalid IPv4 address: " + address);
    }
    return result;
}
}

TcpSocket::TcpSocket() : handle_(-1) {
    ensureRuntime();
    const NativeSocket socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket == invalidSocket) throwSocketError("socket");
    handle_ = toStored(socket);
}

TcpSocket::TcpSocket(std::intptr_t nativeHandle) noexcept : handle_(nativeHandle) {}
TcpSocket::TcpSocket(TcpSocket&& other) noexcept : handle_(other.handle_) { other.handle_ = -1; }
TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) { close(); handle_ = other.handle_; other.handle_ = -1; }
    return *this;
}
TcpSocket::~TcpSocket() { close(); }

void TcpSocket::close() noexcept {
    if (handle_ != -1) { closeNative(toNative(handle_)); handle_ = -1; }
}

void TcpSocket::connectTo(const std::string& address, std::uint16_t port) {
    const auto endpoint = makeAddress(address, port);
    if (::connect(toNative(handle_), reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) < 0)
        throwSocketError("connect");
}

void TcpSocket::bindTo(const std::string& address, std::uint16_t port) {
    const auto endpoint = makeAddress(address, port);
    const int reuse = 1;
#ifdef _WIN32
    setsockopt(toNative(handle_), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
    setsockopt(toNative(handle_), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    if (::bind(toNative(handle_), reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) < 0)
        throwSocketError("bind");
}

void TcpSocket::startListening(int backlog) {
    if (::listen(toNative(handle_), backlog) < 0) throwSocketError("listen");
}

std::intptr_t TcpSocket::acceptConnection() {
    const NativeSocket accepted = ::accept(toNative(handle_), nullptr, nullptr);
    if (accepted == invalidSocket) throwSocketError("accept");
    return toStored(accepted);
}

void TcpSocket::sendAll(std::string_view data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const std::size_t remaining = data.size() - sent;
#ifdef _WIN32
        const int chunk = static_cast<int>(std::min(remaining, static_cast<std::size_t>(std::numeric_limits<int>::max())));
        const int result = ::send(toNative(handle_), data.data() + sent, chunk, 0);
#else
        const auto chunk = std::min(remaining, static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
        const ssize_t result = ::send(toNative(handle_), data.data() + sent, chunk, 0);
#endif
        if (result < 0) {
#ifndef _WIN32
            if (errno == EINTR) continue;
#endif
            throwSocketError("send");
        }
        if (result == 0) throw std::runtime_error("Connection closed while sending");
        sent += static_cast<std::size_t>(result);
    }
}

std::string TcpSocket::receiveSome(std::size_t maxBytes) {
    if (maxBytes == 0) return {};
    std::vector<char> buffer(maxBytes);
#ifdef _WIN32
    const int capacity = static_cast<int>(std::min(maxBytes, static_cast<std::size_t>(std::numeric_limits<int>::max())));
    const int received = ::recv(toNative(handle_), buffer.data(), capacity, 0);
#else
    const auto capacity = std::min(maxBytes, static_cast<std::size_t>(std::numeric_limits<ssize_t>::max()));
    const ssize_t received = ::recv(toNative(handle_), buffer.data(), capacity, 0);
#endif
    if (received < 0) {
#ifndef _WIN32
        if (errno == EINTR) return receiveSome(maxBytes);
#endif
        throwSocketError("recv");
    }
    return std::string(buffer.data(), static_cast<std::size_t>(received));
}
