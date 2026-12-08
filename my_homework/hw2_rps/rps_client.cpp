#include "tcp_client.hpp"
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
char readMove() {
    while (true) {
        std::cout << "Выберите ход: [1] Камень, [2] Бумага, [3] Ножницы: ";
        std::string choice;
        if (!std::getline(std::cin, choice)) throw std::runtime_error("Не удалось прочитать ход");
        if (choice == "1" || choice == "R" || choice == "r") return 'R';
        if (choice == "2" || choice == "P" || choice == "p") return 'P';
        if (choice == "3" || choice == "S" || choice == "s") return 'S';
        std::cout << "Неверный ввод. Попробуйте ещё раз.\n";
    }
}
}
int main(int argc, char* argv[]) {
    const std::string address = argc > 1 ? argv[1] : "127.0.0.1";
    const auto port = static_cast<std::uint16_t>(argc > 2 ? std::stoi(argv[2]) : 12345);
    try {
        TcpClient client;
        client.connect(address, port);
        std::cout << "Подключение к серверу успешно.\n";
        client.sendAll(std::string(1, readMove()));
        std::cout << "Ход отправлен. Ожидание результата...\n";
        const std::string response = client.receiveSome(1);
        if (response.empty()) { std::cerr << "Сервер закрыл соединение без ответа.\n"; return 1; }
        if (response[0] == 'W') std::cout << "Вы победили!\n";
        else if (response[0] == 'L') std::cout << "Вы проиграли.\n";
        else if (response[0] == 'D') std::cout << "Ничья!\n";
        else { std::cerr << "Сервер сообщил об ошибке.\n"; return 1; }
    } catch (const std::exception& e) {
        std::cerr << "Ошибка клиента: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
