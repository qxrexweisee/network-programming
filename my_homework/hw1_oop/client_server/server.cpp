#include "tcp_server.hpp"

#include <iostream>
#include <string>

int main() {
    try {
        constexpr std::uint16_t port = 12345;
        TcpServer server;
        server.bind("0.0.0.0", port);
        server.listen();
        std::cout << "Listening on port " << port << "...\n";

        TcpClient client = server.accept();
        std::cout << "Client connected.\n";
        while (true) {
            const std::string message = client.receiveSome(4096);
            if (message.empty()) break;
            std::cout << message << std::flush;
        }
    } catch (const std::exception& error) {
        std::cerr << "Server error: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
