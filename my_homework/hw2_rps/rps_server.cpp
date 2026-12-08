#include "tcp_server.hpp"
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

namespace {
bool valid(char m) { return m == 'R' || m == 'P' || m == 'S'; }
const char* name(char m) {
    switch (m) { case 'R': return "Камень"; case 'P': return "Бумага"; default: return "Ножницы"; }
}
int winner(char a, char b) {
    if (a == b) return 0;
    if ((a == 'R' && b == 'S') || (a == 'S' && b == 'P') || (a == 'P' && b == 'R')) return 1;
    return -1;
}
}

int main(int argc, char* argv[]) {
    const auto port = static_cast<std::uint16_t>(argc > 1 ? std::stoi(argv[1]) : 12345);
    try {
        TcpServer server;
        server.bind("0.0.0.0", port);
        server.listen(2);
        std::cout << "Сервер КНБ запущен на порту " << port << "\nОжидание первого игрока...\n";
        TcpClient player1 = server.accept();
        std::cout << "Игрок 1 подключился. Ожидание второго игрока...\n";
        TcpClient player2 = server.accept();
        std::cout << "Оба игрока подключились. Ожидание ходов...\n";

        const std::string first = player1.receiveSome(1);
        const std::string second = player2.receiveSome(1);
        if (first.empty() || second.empty() || !valid(first[0]) || !valid(second[0])) {
            player1.sendAll("E"); player2.sendAll("E");
            std::cerr << "Получен некорректный ход.\n";
            return 1;
        }

        std::cout << "Игрок 1: " << name(first[0]) << "\nИгрок 2: " << name(second[0]) << '\n';
        const int result = winner(first[0], second[0]);
        const std::string result1(1, result == 0 ? 'D' : (result == 1 ? 'W' : 'L'));
        const std::string result2(1, result == 0 ? 'D' : (result == -1 ? 'W' : 'L'));
        player1.sendAll(result1);
        player2.sendAll(result2);
        if (result == 0) std::cout << "Результат: ничья!\n";
        else std::cout << "Победил игрок " << (result == 1 ? 1 : 2) << "!\n";
    } catch (const std::exception& e) {
        std::cerr << "Ошибка сервера: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
