#pragma once

#include "tcp_socket.hpp"
#include "tcp_client.hpp"
#include <cstdint>
#include <string>

class TcpServer : private TcpSocket {
public:
    TcpServer() = default;
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;
    TcpServer(TcpServer&&) noexcept = default;
    TcpServer& operator=(TcpServer&&) noexcept = default;

    void bind(const std::string& address, std::uint16_t port);
    void listen(int backlog = 5);
    TcpClient accept();
};
