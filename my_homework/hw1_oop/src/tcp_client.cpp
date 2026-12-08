#include "tcp_client.hpp"

TcpClient::TcpClient() = default;
TcpClient::TcpClient(std::intptr_t nativeHandle) noexcept : TcpSocket(nativeHandle) {}
void TcpClient::connect(const std::string& address, std::uint16_t port) { connectTo(address, port); }
