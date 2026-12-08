#include <iostream>
#include <string>
#include <limits>
#include <stdexcept>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <iomanip>
#include <sstream>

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
    #include <netdb.h>
    #include <unistd.h>
    using socket_t = int;
    constexpr socket_t INVALID_SOCKET_VALUE = -1;
    void close_socket(socket_t s) { close(s); }
#endif

namespace {
constexpr std::uint32_t MAX_FIELD_SIZE = 1024 * 1024;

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

bool send_all(socket_t s, const char* data, std::size_t size) {
    std::size_t sent = 0;
    while (sent < size) {
#ifdef _WIN32
        int n = send(s, data + sent, static_cast<int>(size - sent), 0);
#else
        ssize_t n = send(s, data + sent, size - sent, 0);
#endif
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

bool send_field(socket_t s, const std::string& value) {
    if (value.size() > MAX_FIELD_SIZE)
        throw std::runtime_error("Слишком длинное поле");
    const std::uint32_t length = htonl(static_cast<std::uint32_t>(value.size()));
    return send_all(s, reinterpret_cast<const char*>(&length), sizeof(length)) &&
           (value.empty() || send_all(s, value.data(), value.size()));
}

std::string read_nonempty_line(const std::string& prompt) {
    std::string value;
    while (true) {
        std::cout << prompt;
        if (!std::getline(std::cin, value))
            throw std::runtime_error("Не удалось прочитать ввод");
        if (!value.empty()) return value;
        std::cout << "Поле не должно быть пустым. Повторите ввод.\n";
    }
}

double read_hours() {
    while (true) {
        std::cout << "Ожидаемое время решения (в часах, например 2.5): ";
        std::string input;
        if (!std::getline(std::cin, input))
            throw std::runtime_error("Не удалось прочитать ввод");

        try {
            std::size_t used = 0;
            double value = std::stod(input, &used);
            if (used == input.size() && std::isfinite(value) && value >= 0.0)
                return value;
        } catch (...) {
        }
        std::cout << "Введите неотрицательное вещественное число.\n";
    }
}
} // namespace

int main(int argc, char* argv[]) {
    try {
#ifdef _WIN32
        SocketRuntime runtime;
#endif
        const std::string host = (argc >= 2) ? argv[1] : "127.0.0.1";
        const std::string port = (argc >= 3) ? argv[2] : "54000";

        const std::string applicant = read_nonempty_line("Имя заявителя: ");
        const std::string problem = read_nonempty_line("Описание проблемы: ");
        const std::string priority = read_nonempty_line("Приоритет (низкий/средний/высокий): ");
        const double hours = read_hours();

        std::ostringstream hours_stream;
        hours_stream << std::setprecision(std::numeric_limits<double>::max_digits10) << hours;
        const std::string hours_text = hours_stream.str();

        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* result = nullptr;

        const int lookup = getaddrinfo(host.c_str(), port.c_str(), &hints, &result);
        if (lookup != 0)
            throw std::runtime_error("Не удалось определить адрес сервера: " + host);

        socket_t sock = INVALID_SOCKET_VALUE;
        for (addrinfo* p = result; p != nullptr; p = p->ai_next) {
            sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (sock == INVALID_SOCKET_VALUE) continue;
            if (connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) break;
            close_socket(sock);
            sock = INVALID_SOCKET_VALUE;
        }
        freeaddrinfo(result);

        if (sock == INVALID_SOCKET_VALUE)
            throw std::runtime_error("Не удалось подключиться к серверу");

        const bool ok = send_field(sock, applicant) &&
                        send_field(sock, problem) &&
                        send_field(sock, priority) &&
                        send_field(sock, hours_text);
        close_socket(sock);

        if (!ok) throw std::runtime_error("Ошибка при отправке заявки");
        std::cout << "\nЗаявка успешно отправлена в техническую поддержку.\n";
    } catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
