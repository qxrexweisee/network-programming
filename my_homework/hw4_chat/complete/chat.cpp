#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <memory>
#include <sstream>
#include <cstring>
#include <cstdlib>

#ifdef _WIN32
    #define NOMINMAX
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <conio.h>
    #pragma comment(lib, "Ws2_32.lib")
    using socket_t = SOCKET;
    constexpr socket_t INVALID_SOCK = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <errno.h>
    using socket_t = int;
    constexpr socket_t INVALID_SOCK = -1;
#endif

constexpr int DEFAULT_PORT = 54000;
constexpr std::size_t BUFFER_SIZE = 4096;
#ifdef _WIN32
using socket_length_t = int;
#else
using socket_length_t = socklen_t;
#endif

bool initialize_sockets() {
#ifdef _WIN32
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
    return true;
#endif
}
void close_socket(socket_t s) {
    if (s == INVALID_SOCK) return;
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}
void cleanup_sockets() {
#ifdef _WIN32
    WSACleanup();
#endif
}
bool send_all(socket_t s, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
#ifdef _WIN32
        int n = send(s, data.data() + sent, static_cast<int>(data.size() - sent), 0);
#else
        ssize_t n = send(s, data.data() + sent, data.size() - sent, 0);
#endif
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}
bool set_non_blocking(socket_t s) {
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(s, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}
bool would_block() {
#ifdef _WIN32
    return WSAGetLastError() == WSAEWOULDBLOCK;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK;
#endif
}
bool extract_line(std::string& buffer, std::string& line) {
    std::size_t pos = buffer.find('\n');
    if (pos == std::string::npos) return false;
    line = buffer.substr(0, pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    buffer.erase(0, pos + 1);
    return true;
}
socket_t create_server_socket(int port) {
    socket_t server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCK) return INVALID_SOCK;
    int reuse = 1;
#ifdef _WIN32
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#else
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(server, SOMAXCONN) != 0) {
        close_socket(server);
        return INVALID_SOCK;
    }
    return server;
}
socket_t connect_to_server(const std::string& host, int port) {
    socket_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCK) return INVALID_SOCK;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        close_socket(s);
        return INVALID_SOCK;
    }
    if (connect(s, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        close_socket(s);
        return INVALID_SOCK;
    }
    return s;
}

// Многопоточный сервер: отдельный поток на каждого клиента.
struct ThreadClient {
    socket_t socket = INVALID_SOCK;
    std::string name;
    std::mutex send_mutex;
};
std::vector<std::shared_ptr<ThreadClient>> thread_clients;
std::mutex clients_mutex;
std::mutex console_mutex;

void print_server(const std::string& text) {
    std::lock_guard<std::mutex> lock(console_mutex);
    std::cout << text << std::endl;
}
void broadcast_threaded(const std::shared_ptr<ThreadClient>& sender, const std::string& message) {
    std::lock_guard<std::mutex> list_lock(clients_mutex);
    for (const auto& client : thread_clients) {
        if (client == sender) continue;
        std::lock_guard<std::mutex> send_lock(client->send_mutex);
        send_all(client->socket, message + "\n");
    }
}
void threaded_client_worker(socket_t client_socket) {
    auto client = std::make_shared<ThreadClient>();
    client->socket = client_socket;
    std::string buffer;
    char data[BUFFER_SIZE];
    bool got_name = false;
    while (true) {
#ifdef _WIN32
        int n = recv(client_socket, data, sizeof(data), 0);
#else
        ssize_t n = recv(client_socket, data, sizeof(data), 0);
#endif
        if (n <= 0) break;
        buffer.append(data, static_cast<std::size_t>(n));
        std::string line;
        while (extract_line(buffer, line)) {
            if (!got_name) {
                client->name = line.empty() ? "Без имени" : line;
                {
                    std::lock_guard<std::mutex> lock(clients_mutex);
                    thread_clients.push_back(client);
                }
                got_name = true;
                print_server("Подключился пользователь: " + client->name);
            } else {
                const std::string message = client->name + ": " + line;
                print_server(message);
                broadcast_threaded(client, message);
            }
        }
    }
    if (got_name) {
        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            thread_clients.erase(std::remove(thread_clients.begin(), thread_clients.end(), client),
                                 thread_clients.end());
        }
        print_server("Отключился пользователь: " + client->name);
    }
    close_socket(client_socket);
}
int run_threaded_server(int port) {
    socket_t server = create_server_socket(port);
    if (server == INVALID_SOCK) {
        std::cerr << "Не удалось создать серверный сокет.\n";
        return 1;
    }
    std::cout << "Многопоточный сервер запущен на порту " << port << '\n';
    while (true) {
        sockaddr_in client_address{};
        socket_length_t length = sizeof(client_address);
        socket_t client = accept(server, reinterpret_cast<sockaddr*>(&client_address), &length);
        if (client != INVALID_SOCK) std::thread(threaded_client_worker, client).detach();
    }
    close_socket(server);
    return 0;
}

// Многопоточный клиент: ввод и получение сообщений выполняются параллельно.
int run_threaded_client(const std::string& host, int port, const std::string& name) {
    socket_t s = connect_to_server(host, port);
    if (s == INVALID_SOCK) {
        std::cerr << "Не удалось подключиться к серверу.\n";
        return 1;
    }
    if (!send_all(s, name + "\n")) {
        close_socket(s);
        return 1;
    }
    std::mutex output_mutex;
    std::atomic<bool> connected{true};
    std::thread receiver([&]() {
        char data[BUFFER_SIZE];
        std::string buffer;
        while (connected) {
#ifdef _WIN32
            int n = recv(s, data, sizeof(data), 0);
#else
            ssize_t n = recv(s, data, sizeof(data), 0);
#endif
            if (n <= 0) break;
            buffer.append(data, static_cast<std::size_t>(n));
            std::string line;
            while (extract_line(buffer, line)) {
                std::lock_guard<std::mutex> lock(output_mutex);
                std::cout << "\n" << line << "\n> " << std::flush;
            }
        }
        connected = false;
    });
    std::cout << "Подключено к " << host << ':' << port << ". Для выхода введите /quit\n";
    std::string message;
    while (connected && std::getline(std::cin, message)) {
        if (message == "/quit" || !send_all(s, message + "\n")) break;
    }
    connected = false;
#ifdef _WIN32
    shutdown(s, SD_BOTH);
#else
    shutdown(s, SHUT_RDWR);
#endif
    close_socket(s);
    if (receiver.joinable()) receiver.join();
    return 0;
}

// Polling-сервер: все сокеты опрашиваются через select(), без рабочих потоков.
struct PollClient {
    socket_t socket = INVALID_SOCK;
    std::string name;
    std::string buffer;
};
void remove_invalid_clients(std::vector<PollClient>& clients) {
    clients.erase(std::remove_if(clients.begin(), clients.end(),
        [](const PollClient& c) { return c.socket == INVALID_SOCK; }), clients.end());
}
void broadcast_polling(const std::vector<PollClient>& clients, socket_t sender,
                       const std::string& message) {
    for (const auto& client : clients) {
        if (client.socket != INVALID_SOCK && client.socket != sender)
            send_all(client.socket, message + "\n");
    }
}
int run_polling_server(int port) {
    socket_t server = create_server_socket(port);
    if (server == INVALID_SOCK || !set_non_blocking(server)) {
        std::cerr << "Не удалось запустить polling-сервер.\n";
        close_socket(server);
        return 1;
    }
    std::vector<PollClient> clients;
    std::cout << "Polling-сервер запущен на порту " << port << '\n';
    while (true) {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(server, &read_set);
        socket_t max_socket = server;
        for (const auto& c : clients) {
            if (c.socket != INVALID_SOCK) {
                FD_SET(c.socket, &read_set);
#ifndef _WIN32
                if (c.socket > max_socket) max_socket = c.socket;
#endif
            }
        }
        timeval timeout{};
        timeout.tv_usec = 200000;
#ifdef _WIN32
        int ready = select(0, &read_set, nullptr, nullptr, &timeout);
#else
        int ready = select(max_socket + 1, &read_set, nullptr, nullptr, &timeout);
#endif
        if (ready < 0) continue;
        if (FD_ISSET(server, &read_set)) {
            while (true) {
                sockaddr_in addr{};
                socket_length_t len = sizeof(addr);
                socket_t s = accept(server, reinterpret_cast<sockaddr*>(&addr), &len);
                if (s == INVALID_SOCK) break;
                clients.push_back(PollClient{s, "", ""});
                std::cout << "Новое подключение.\n";
            }
        }
        for (auto& client : clients) {
            if (client.socket == INVALID_SOCK || !FD_ISSET(client.socket, &read_set)) continue;
            char data[BUFFER_SIZE];
#ifdef _WIN32
            int n = recv(client.socket, data, sizeof(data), 0);
#else
            ssize_t n = recv(client.socket, data, sizeof(data), 0);
#endif
            if (n <= 0) {
                if (n == 0 || !would_block()) {
                    std::cout << "Отключился пользователь: "
                              << (client.name.empty() ? "неизвестен" : client.name) << '\n';
                    close_socket(client.socket);
                    client.socket = INVALID_SOCK;
                }
                continue;
            }
            client.buffer.append(data, static_cast<std::size_t>(n));
            std::string line;
            while (extract_line(client.buffer, line)) {
                if (client.name.empty()) {
                    client.name = line.empty() ? "Без имени" : line;
                    std::cout << "Пользователь вошёл: " << client.name << '\n';
                } else {
                    std::string message = client.name + ": " + line;
                    std::cout << message << '\n';
                    broadcast_polling(clients, client.socket, message);
                }
            }
        }
        // Удаляем элементы с INVALID_SOCKET из массива клиентов.
        remove_invalid_clients(clients);
    }
    close_socket(server);
    return 0;
}

// Polling-клиент: проверка сокета и клавиатуры без отдельного потока.
bool console_key_available() {
#ifdef _WIN32
    return _kbhit() != 0;
#else
    fd_set set;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    timeval tv{};
    return select(STDIN_FILENO + 1, &set, nullptr, nullptr, &tv) > 0;
#endif
}
char read_console_char() {
#ifdef _WIN32
    return static_cast<char>(_getch());
#else
    char c = 0;
    if (read(STDIN_FILENO, &c, 1) != 1) return 0;
    return c;
#endif
}
int run_polling_client(const std::string& host, int port, const std::string& name) {
    socket_t s = connect_to_server(host, port);
    if (s == INVALID_SOCK) {
        std::cerr << "Не удалось подключиться к серверу.\n";
        return 1;
    }
    if (!send_all(s, name + "\n") || !set_non_blocking(s)) {
        close_socket(s);
        return 1;
    }
    std::cout << "Polling-клиент подключён. Вводите сообщения; /quit — выход.\n";
    std::string input, incoming;
    bool running = true;
    while (running) {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(s, &read_set);
        timeval timeout{};
        timeout.tv_usec = 100000;
#ifdef _WIN32
        int ready = select(0, &read_set, nullptr, nullptr, &timeout);
#else
        int ready = select(s + 1, &read_set, nullptr, nullptr, &timeout);
#endif
        if (ready > 0 && FD_ISSET(s, &read_set)) {
            char data[BUFFER_SIZE];
#ifdef _WIN32
            int n = recv(s, data, sizeof(data), 0);
#else
            ssize_t n = recv(s, data, sizeof(data), 0);
#endif
            if (n <= 0) {
                if (n == 0 || !would_block()) {
                    std::cout << "\nСоединение с сервером закрыто.\n";
                    break;
                }
            } else {
                incoming.append(data, static_cast<std::size_t>(n));
                std::string line;
                while (extract_line(incoming, line))
                    std::cout << "\n" << line << "\n> " << input << std::flush;
            }
        }
        while (console_key_available()) {
            char c = read_console_char();
            if (c == '\r' || c == '\n') {
                std::cout << '\n';
                if (input == "/quit") {
                    running = false;
                    break;
                }
                if (!input.empty() && !send_all(s, input + "\n")) {
                    running = false;
                    break;
                }
                input.clear();
                std::cout << "> " << std::flush;
            } else if (c == '\b' || c == 127) {
                if (!input.empty()) {
                    input.pop_back();
                    std::cout << "\b \b" << std::flush;
                }
            } else if (static_cast<unsigned char>(c) >= 32 && c != 127) {
                input.push_back(c);
                std::cout << c << std::flush;
            }
        }
    }
    close_socket(s);
    return 0;
}

int parse_port(const char* value) {
    int port = std::atoi(value);
    return (port > 0 && port <= 65535) ? port : DEFAULT_PORT;
}
void print_usage(const char* program) {
    std::cout << "Использование:\n"
              << "  " << program << " server-threaded [port]\n"
              << "  " << program << " client-threaded <host> <name> [port]\n"
              << "  " << program << " server-poll [port]\n"
              << "  " << program << " client-poll <host> <name> [port]\n";
}
int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 0;
    }
    if (!initialize_sockets()) {
        std::cerr << "Ошибка инициализации сокетов.\n";
        return 1;
    }
    std::string mode = argv[1];
    int result = 0;
    if (mode == "server-threaded") {
        int port = argc >= 3 ? parse_port(argv[2]) : DEFAULT_PORT;
        result = run_threaded_server(port);
    } else if (mode == "client-threaded" && argc >= 4) {
        int port = argc >= 5 ? parse_port(argv[4]) : DEFAULT_PORT;
        result = run_threaded_client(argv[2], port, argv[3]);
    } else if (mode == "server-poll") {
        int port = argc >= 3 ? parse_port(argv[2]) : DEFAULT_PORT;
        result = run_polling_server(port);
    } else if (mode == "client-poll" && argc >= 4) {
        int port = argc >= 5 ? parse_port(argv[4]) : DEFAULT_PORT;
        result = run_polling_client(argv[2], port, argv[3]);
    } else {
        print_usage(argv[0]);
        result = 1;
    }
    cleanup_sockets();
    return result;
}
