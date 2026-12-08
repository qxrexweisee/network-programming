#include "platform.hpp"
#include "Game.hpp"
#include <array>
#include <iostream>
#include <string>

struct Player {
    sockaddr_in address{};
    bool connected = false;
    char symbol = '?';
};

int main() {
    try {
        NetInit runtime;
        socket_t server = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (server == invalid_socket) throw std::runtime_error("socket() failed");

        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = htons(SERVER_PORT);
        local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(server, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
            closeSocket(server);
            throw std::runtime_error("bind() failed on 127.0.0.1:12350");
        }

        Game game;
        std::array<Player, 2> players{{Player{{}, false, 'X'}, Player{{}, false, 'O'}}};
        auto both = [&] { return players[0].connected && players[1].connected; };
        auto sendState = [&](Player& p) {
            std::string state = "STATE " + game.serialize();
            if (!both()) state += " WAIT";
            else if (game.winner() != '.') state += " WIN " + std::string(1, game.winner());
            else if (game.isDraw()) state += " DRAW";
            else state += " TURN " + std::string(1, game.currentTurn());
            sendPacket(server, p.address, state);
        };
        auto broadcastState = [&] { for (auto& p : players) if (p.connected) sendState(p); };
        std::cout << "UDP Tic-Tac-Toe server listening on 127.0.0.1:" << SERVER_PORT << '\n';

        while (true) {
            sockaddr_in sender{};
            std::string message;
            if (!receivePacket(server, sender, message)) continue;

            int index = -1;
            for (int i = 0; i < 2; ++i)
                if (players[i].connected && sameAddress(players[i].address, sender)) index = i;

            if (message == "JOIN") {
                if (index == -1) {
                    for (int i = 0; i < 2; ++i) if (!players[i].connected) {
                        players[i].address = sender;
                        players[i].connected = true;
                        index = i;
                        std::cout << "Player " << players[i].symbol << " joined\n";
                        break;
                    }
                }
                if (index == -1) { sendPacket(server, sender, "BUSY"); continue; }
                sendPacket(server, sender, "ROLE " + std::string(1, players[index].symbol));
                broadcastState();
                continue;
            }

            if (index == -1) {
                sendPacket(server, sender, "ERROR: send JOIN first");
                continue;
            }
            Player& player = players[index];

            if (message == "STATUS") {
                sendState(player);
            } else if (message == "QUIT") {
                sendPacket(server, sender, "BYE");
                std::cout << "Player " << player.symbol << " left\n";
                player.connected = false;
                game.reset();
                for (auto& p : players) if (p.connected) sendPacket(server, p.address, "OPPONENT_LEFT");
                broadcastState();
            } else if (message == "RESTART") {
                if (!both()) sendPacket(server, sender, "ERROR: waiting for opponent");
                else if (!game.finished()) sendPacket(server, sender, "ERROR: game is still running");
                else { game.reset(); broadcastState(); }
            } else if (message.rfind("MOVE ", 0) == 0) {
                int cell = 0;
                try { cell = std::stoi(message.substr(5)); }
                catch (...) { sendPacket(server, sender, "ERROR: invalid cell"); continue; }
                if (!both()) sendPacket(server, sender, "ERROR: waiting for opponent");
                else {
                    const std::string result = game.move(player.symbol, cell);
                    if (result != "OK") sendPacket(server, sender, result);
                    broadcastState();
                }
            } else {
                sendPacket(server, sender, "ERROR: unknown command");
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << '\n';
        return 1;
    }
}
