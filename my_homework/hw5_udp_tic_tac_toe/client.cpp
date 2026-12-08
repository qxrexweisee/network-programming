#include "platform.hpp"
#include <atomic>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

std::atomic<bool> running{true};
std::mutex outputMutex;

void print(const std::string& text) {
    std::lock_guard<std::mutex> lock(outputMutex);
    std::cout << text << std::endl;
}
std::string boardText(const std::string& board) {
    if (board.size() != 9) return "Invalid board state";
    std::string out;
    for (int i = 0; i < 9; ++i) {
        char c = board[static_cast<std::size_t>(i)];
        if (c == '.') c = static_cast<char>('1' + i);
        out += ' '; out += c; out += ' ';
        if (i % 3 != 2) out += '|';
        else if (i != 8) out += "\n---+---+---\n";
    }
    return out;
}
void receiverLoop(socket_t sock, const sockaddr_in server) {
    char role = '?';
    while (running) {
        sockaddr_in from{};
        std::string message;
        if (!receivePacket(sock, from, message)) continue;
        if (!sameAddress(from, server)) continue;
        if (message.rfind("ROLE ", 0) == 0 && message.size() == 6) {
            role = message[5];
            print("You are player " + std::string(1, role));
        } else if (message == "BUSY") {
            print("Server is full.");
            running = false;
        } else if (message == "BYE") {
            running = false;
        } else if (message == "OPPONENT_LEFT") {
            print("Opponent disconnected.");
        } else if (message.rfind("STATE ", 0) == 0) {
            const auto first = message.find(' ');
            const auto second = message.find(' ', first + 1);
            if (second == std::string::npos) continue;
            const std::string board = message.substr(first + 1, second - first - 1);
            const std::string state = message.substr(second + 1);
            std::string output = "\n" + boardText(board) + "\n";
            if (state == "WAIT") output += "Waiting for another player...";
            else if (state.rfind("TURN ", 0) == 0)
                output += state.back() == role ? "Your turn. Enter 1-9." : "Opponent's turn.";
            else if (state.rfind("WIN ", 0) == 0)
                output += state.back() == role ? "You win! Type .restart." : "You lose. Type .restart.";
            else if (state == "DRAW") output += "Draw. Type .restart.";
            print(output);
        } else {
            print(message);
        }
    }
}

int main() {
    try {
        NetInit runtime;
        socket_t sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock == invalid_socket) throw std::runtime_error("socket() failed");

#ifdef _WIN32
        DWORD timeout = 500;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
#else
        timeval timeout{}; timeout.tv_usec = 500000;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
#endif
        sockaddr_in server{};
        server.sin_family = AF_INET;
        server.sin_port = htons(SERVER_PORT);
        server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

        if (!sendPacket(sock, server, "JOIN")) {
            closeSocket(sock);
            throw std::runtime_error("Cannot send JOIN");
        }
        std::thread receiver(receiverLoop, sock, server);
        std::cout << "Commands: 1-9 move, .status, .restart, .exit\n";
        std::string input;
        while (running && std::getline(std::cin, input)) {
            std::string command;
            if (input == ".exit") { sendPacket(sock, server, "QUIT"); break; }
            else if (input == ".status") command = "STATUS";
            else if (input == ".restart") command = "RESTART";
            else if (input.size() == 1 && input[0] >= '1' && input[0] <= '9') command = "MOVE " + input;
            else { print("Enter 1-9, .status, .restart or .exit."); continue; }
            sendPacket(sock, server, command);
        }
        running = false;
#ifdef _WIN32
        shutdown(sock, SD_BOTH);
#else
        shutdown(sock, SHUT_RDWR);
#endif
        if (receiver.joinable()) receiver.join();
        closeSocket(sock);
    } catch (const std::exception& e) {
        std::cerr << "Client error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
