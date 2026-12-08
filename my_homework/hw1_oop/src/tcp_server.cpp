#include "tcp_server.hpp"

void TcpServer::bind(const std::string& address, std::uint16_t port) { bindTo(address, port); }
void TcpServer::listen(int backlog) { startListening(backlog); }
TcpClient TcpServer::accept() { return TcpClient(acceptConnection()); }
