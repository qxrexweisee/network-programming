#include <iostream>
#include <fstream>
#include <string>
#include <cstdint>
#include <stdexcept>
#include <limits>
#include <cmath>
#include <iomanip>
#include <ctime>

#ifdef _WIN32
    #define NOMINMAX
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using socket_t = SOCKET;
    constexpr socket_t INVALID_SOCKET_VALUE = INVALID_SOCKET;
    void close_socket(socket_t s) { closesocket(s); }
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <unistd.h>
    using socket_t = int;
    constexpr socket_t INVALID_SOCKET_VALUE = -1;
    void close_socket(socket_t s) { close(s); }
#endif

namespace {
constexpr std::uint32_t MAX_FIELD_SIZE = 1024 * 1024;
constexpr unsigned short DEFAULT_PORT = 54000;

#ifdef _WIN32
class SocketRuntime {
public:
    SocketRuntime() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("Не удалось инициализировать Winsock");
    }
    ~SocketRuntime() { WSACleanup(); }
};
#endif

bool receive_all(socket_t s, char* data, std::size_t size) {
    std::size_t received = 0;
    while (received < size) {
#ifdef _WIN32
        int n = recv(s, data + received, static_cast<int>(size - received), 0);
#else
        ssize_t n = recv(s, data + received, size - received, 0);
#endif
        if (n <= 0) return false;
        received += static_cast<std::size_t>(n);
    }
    return true;
}

bool receive_field(socket_t s, std::string& value) {
    std::uint32_t network_length = 0;
    if (!receive_all(s, reinterpret_cast<char*>(&network_length), sizeof(network_length)))
        return false;

    const std::uint32_t length = ntohl(network_length);
    if (length > MAX_FIELD_SIZE)
        throw std::runtime_error("Получено поле недопустимого размера");

    value.assign(length, '\0');
    return length == 0 || receive_all(s, value.data(), length);
}

std::string current_time() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local);
    return buffer;
}

struct Ticket {
    std::string applicant;
    std::string problem;
    std::string priority;
    double hours{};
};

bool parse_hours(const std::string& text, double& value) {
    try {
        std::size_t used = 0;
        value = std::stod(text, &used);
        return used == text.size() && std::isfinite(value) && value >= 0.0;
    } catch (...) {
        return false;
    }
}

void print_ticket(const Ticket& ticket, std::ostream& out) {
    out << "Дата получения: " << current_time() << '\n'
        << "Заявитель: " << ticket.applicant << '\n'
        << "Описание проблемы: " << ticket.problem << '\n'
        << "Приоритет: " << ticket.priority << '\n'
        << "Ожидаемое время решения: "
        << std::setprecision(std::numeric_limits<double>::max_digits10)
        << ticket.hours << " ч.\n"
        << "----------------------------------------\n";
}
} // namespace

int main(int argc, char* argv[]) {
    try {
#ifdef _WIN32
        SocketRuntime runtime;
#endif
        unsigned short port = DEFAULT_PORT;
        if (argc >= 2) {
            const int parsed = std::stoi(argv[1]);
            if (parsed < 1 || parsed > 65535)
                throw std::runtime_error("Порт должен быть в диапазоне 1..65535");
            port = static_cast<unsigned short>(parsed);
        }

        socket_t listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listener == INVALID_SOCKET_VALUE)
            throw std::runtime_error("Не удалось создать серверный сокет");

        int reuse = 1;
#ifdef _WIN32
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_ANY);
        address.sin_port = htons(port);

        if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
            close_socket(listener);
            throw std::runtime_error("Не удалось привязать сокет к порту");
        }
        if (listen(listener, SOMAXCONN) < 0) {
            close_socket(listener);
            throw std::runtime_error("Не удалось запустить прослушивание порта");
        }

        std::cout << "Сервер технической поддержки запущен. Порт: " << port << '\n'
                  << "Ожидание заявок... (Ctrl+C для остановки)\n";

        while (true) {
            sockaddr_in client_address{};
#ifdef _WIN32
            int client_length = sizeof(client_address);
#else
            socklen_t client_length = sizeof(client_address);
#endif
            socket_t client = accept(listener,
                                     reinterpret_cast<sockaddr*>(&client_address),
                                     &client_length);
            if (client == INVALID_SOCKET_VALUE) continue;

            try {
                Ticket ticket;
                std::string hours_text;
                const bool received =
                    receive_field(client, ticket.applicant) &&
                    receive_field(client, ticket.problem) &&
                    receive_field(client, ticket.priority) &&
                    receive_field(client, hours_text);

                if (!received) {
                    std::cerr << "Клиент отключился до завершения передачи заявки.\n";
                } else if (!parse_hours(hours_text, ticket.hours)) {
                    std::cerr << "Получено некорректное значение времени решения.\n";
                } else {
                    std::cout << "\n=== Получена новая заявка ===\n";
                    print_ticket(ticket, std::cout);

                    std::ofstream file("tickets.txt", std::ios::app);
                    if (!file) {
                        std::cerr << "Не удалось открыть файл tickets.txt для записи.\n";
                    } else {
                        file << "=== Заявка ===\n";
                        print_ticket(ticket, file);
                        std::cout << "Заявка также записана в tickets.txt.\n";
                    }
                }
            } catch (const std::exception& e) {
                std::cerr << "Ошибка обработки клиента: " << e.what() << '\n';
            }
            close_socket(client);
        }

        close_socket(listener);
    } catch (const std::exception& e) {
        std::cerr << "Ошибка сервера: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
