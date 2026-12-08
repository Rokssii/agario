#pragma once

// Одна TCP-сессия игрока.
//
// По этому каналу ходят короткие надёжные команды: вход, ввод, деление,
// смерть, таблица рекордов. Снимки мира здесь не отправляются — они большие
// и устаревают через 50 мс, для них есть UDP.
//
// Жизнь объекта — цепочка асинхронных операций, а не цикл read/write.
// start() запускает doReadHeader. Тот читает ровно 3 байта, проверяет длину
// и зовёт doReadBody. Тело разбирается, команда применяется к Game, затем
// снова doReadHeader. Пока колбэк не вернулся, поток asio свободен и может
// тикать мир или принимать другую сессию.
//
// Запись устроена отдельной цепочкой. async_write нельзя запускать второй раз,
// пока первый не закончился: Boost.Asio тогда не гарантирует, что байты
// лягут в сокет в порядке вызовов. WELCOME и DIED могли бы перемешаться.
// Поэтому send() только кладёт кадр в queue_. В сокет пишет doWrite, и только
// если writing_ ещё false. Колбэк снимает отправленный кадр и зовёт doWrite
// снова, пока очередь не опустеет.
//
// Сессия держит shared_ptr на себя внутри колбэков (shared_from_this).
// Иначе объект уничтожился бы, пока сокет ещё читает. main хранит сессию
// слабо (weak_ptr) и сильно только пока игрок не прислал JOIN.

#include <boost/asio.hpp>

#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "game.h"
#include "records.h"
#include "udp_server.h"

namespace net = boost::asio;
using tcp = net::ip::tcp;

class TcpSession : public std::enable_shared_from_this<TcpSession>
{
public:
    TcpSession(tcp::socket socket, UdpServer& udp, Game& game, Records& records);
    void start();
    void close();
    void send(std::vector<uint8_t> data);

    uint32_t playerId() const { return playerId_; }
    bool isOpen() const { return socket_.is_open() && !closed_; }
    std::chrono::steady_clock::time_point startedAt() const { return startedAt_; }

private:
    void doReadHeader();
    void doReadBody(uint8_t type, uint16_t length);
    void doWrite();
    void handleJoin(const std::vector<uint8_t>& body);
    uint32_t makeToken();

    tcp::socket socket_;
    UdpServer& udp_;
    Game& game_;
    Records& records_;
    uint32_t playerId_ = 0;
    uint32_t token_ = 0;
    bool closed_ = false;
    bool writing_ = false;
    std::chrono::steady_clock::time_point startedAt_{std::chrono::steady_clock::now()};
    std::deque<std::shared_ptr<std::vector<uint8_t>>> queue_;
    uint8_t header_[3]{};
    std::vector<uint8_t> body_;
};
