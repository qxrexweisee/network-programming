#include "network.hpp"
#include <iostream>

int main() {
    try {
        NetworkRuntime runtime;
        constexpr std::uint16_t port = 12345;
        socket_t listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == invalid_socket) throw std::runtime_error("socket() failed");

        int reuse = 1;
#ifdef _WIN32
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
            listen(listener, 2) != 0) {
            close_socket(listener);
            throw std::runtime_error("bind() or listen() failed");
        }

        std::cout << "Synchronous chat server: 127.0.0.1:" << port << '\n';
        std::cout << "Waiting for client 1...\n";
        socket_t first = accept(listener, nullptr, nullptr);
        if (first == invalid_socket) {
            close_socket(listener);
            throw std::runtime_error("accept() for client 1 failed");
        }
        std::cout << "Client 1 connected. Waiting for client 2...\n";
        socket_t second = accept(listener, nullptr, nullptr);
        if (second == invalid_socket) {
            close_socket(first);
            close_socket(listener);
            throw std::runtime_error("accept() for client 2 failed");
        }

        const bool roles_sent = send_line(first, "ROLE 1") && send_line(second, "ROLE 2");
        if (roles_sent) {
            socket_t from = first;
            socket_t to = second;
            int role = 1;
            std::string message;
            while (receive_line(from, message)) {
                std::cout << "Client " << role << ": " << message << '\n';
                if (!send_line(to, message)) break;
                if (message == ".exit") break;
                std::swap(from, to);
                role = role == 1 ? 2 : 1;
            }
        }
        std::cout << "Chat finished.\n";
        close_socket(first);
        close_socket(second);
        close_socket(listener);
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
