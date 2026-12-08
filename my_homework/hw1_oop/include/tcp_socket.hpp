#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Базовая RAII-обёртка над TCP-сокетом. Низкоуровневые типы ОС
// и системные заголовки остаются внутри реализации.
class TcpSocket {
public:
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;
    virtual ~TcpSocket();

protected:
    TcpSocket();
    explicit TcpSocket(std::intptr_t nativeHandle) noexcept;

    void connectTo(const std::string& address, std::uint16_t port);
    void bindTo(const std::string& address, std::uint16_t port);
    void startListening(int backlog);
    std::intptr_t acceptConnection();

    void sendAll(std::string_view data);
    std::string receiveSome(std::size_t maxBytes);

private:
    std::intptr_t handle_;
    void close() noexcept;
};
