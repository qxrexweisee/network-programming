#pragma once

#include "tcp_socket.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

class TcpServer;

class TcpClient : private TcpSocket {
public:
    TcpClient();
    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;
    TcpClient(TcpClient&&) noexcept = default;
    TcpClient& operator=(TcpClient&&) noexcept = default;

    using TcpSocket::sendAll;
    using TcpSocket::receiveSome;

    void connect(const std::string& address, std::uint16_t port);

private:
    explicit TcpClient(std::intptr_t nativeHandle) noexcept;
    friend class TcpServer;
};
