#include "network.hpp"
#include <iostream>

int main() {
    try {
        NetworkRuntime runtime;
        socket_t server = connect_loopback(12345);
        if (server == invalid_socket) throw std::runtime_error("Cannot connect to 127.0.0.1:12345");

        std::string role;
        if (!receive_line(server, role) || (role != "ROLE 1" && role != "ROLE 2")) {
            close_socket(server);
            throw std::runtime_error("Invalid role received from server");
        }
        const bool my_turn_first = role == "ROLE 1";
        bool my_turn = my_turn_first;
        std::cout << "Connected as client " << (my_turn_first ? "1" : "2")
                  << ". Enter .exit to finish.\n";
        while (true) {
            std::string message;
            if (my_turn) {
                std::cout << "You: " << std::flush;
                if (!std::getline(std::cin, message)) message = ".exit";
                if (!send_line(server, message)) break;
                if (message == ".exit") break;
            } else {
                std::cout << "Waiting for partner...\n";
                if (!receive_line(server, message)) break;
                std::cout << "Partner: " << message << '\n';
                if (message == ".exit") break;
            }
            my_turn = !my_turn;
        }
        std::cout << "Chat disconnected.\n";
        close_socket(server);
    } catch (const std::exception& e) {
        std::cerr << "Client error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
