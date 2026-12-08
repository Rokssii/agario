#pragma once

// Рассылка снимков мира.
//
// TCP здесь не используется: снимок большой и устаревает через 50 мс,
// потеря одного пакета не страшна. Зато адрес получателя надо проверить.
//
// Порядок такой:
//   1. TCP-сессия в JOIN вызывает authorize(id, token). В карте появляется
//      запись с жетоном и без адреса. Старый адрес, если был, стирается:
//      после смерти и нового входа hello нужно прислать заново.
//   2. Клиент шлёт на UDP-порт 8 байт: uint32 id и uint32 token, little-endian.
//      Это не кадр с заголовком типа, а отдельное рукопожатие.
//   3. doReceive сравнивает жетон. Ноль не подходит никогда. Чужой адрес
//      при неверном жетоне просто игнорируется, сокет приёма не закрывается.
//   4. broadcast копирует конечные точки под мьютексом, отпускает мьютекс
//      и только потом ставит async_send_to. Держать мьютекс вокруг отправки
//      нельзя: колбэк приёма тоже его берёт, а отправка может завершиться
//      синхронно и тут же войти в приём.
//
// Буфер приёма — 64 байта при рукопожатии в 8. Лишние байты не рвут цикл,
// но в проверку идут только первые восемь.

#include <boost/asio.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace net = boost::asio;
using udp = net::ip::udp;
using boost::system::error_code;

class UdpServer : public std::enable_shared_from_this<UdpServer>
{
public:
    UdpServer(net::io_context& ioc, uint16_t port);

    void start();

    // Запомнить жетон. Конечная точка появится, когда придёт hello с этим жетоном.
    void authorize(uint32_t id, uint32_t token);
    void clear(uint32_t id);

    // Послать один и тот же кадр всем, кто уже представился правильным жетоном.
    void broadcast(std::vector<uint8_t> packet);

private:
    struct Client
    {
        uint32_t token = 0;
        bool hasEndpoint = false;
        udp::endpoint endpoint;
    };

    void doReceive();

    udp::socket socket_;
    udp::endpoint sender_;
    // Hello — это 8 байт. Буфер больше, чтобы лишние байты не рвали приём.
    std::array<uint8_t, 64> recv_{};
    // Сейчас io_context крутится в одном потоке, и мьютекс ничего не ждёт.
    // Он оставлен как граница: карта клиентов — общие данные приёма и рассылки.
    std::mutex mutex_;
    std::unordered_map<uint32_t, Client> clients_;
};
