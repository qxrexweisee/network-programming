#include "tcp_client.hpp"

#include <iostream>
#include <string>

int main() {
    try {
        std::string address;
        unsigned int port = 0;
        std::cout << "Server IPv4 address:port (example 127.0.0.1:12345): ";
        std::string endpoint;
        std::getline(std::cin, endpoint);
        const auto separator = endpoint.rfind(':');
        if (separator == std::string::npos) throw std::invalid_argument("Expected address:port");
        address = endpoint.substr(0, separator);
        port = static_cast<unsigned int>(std::stoul(endpoint.substr(separator + 1)));
        if (port == 0 || port > 65535) throw std::invalid_argument("Port must be from 1 to 65535");

        TcpClient client;
        client.connect(address, static_cast<std::uint16_t>(port));
        std::cout << "Connected. Enter messages (.exit to quit).\n";
        std::string line;
        while (std::getline(std::cin, line) && line != ".exit") {
            client.sendAll(line);
            client.sendAll("\n");
        }
    } catch (const std::exception& error) {
        std::cerr << "Client error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
