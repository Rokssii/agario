// Точка входа сервера.
//
// Один поток крутит io_context: приём TCP, приём UDP и таймер тика.
// Пока колбэк не вернулся, другой колбэк не начнётся. Игровой мир поэтому
// не нуждается в своём мьютексе: Game трогают только из этого потока.
// Мьютекс есть лишь у карты UDP-адресов, как граница модуля, а не потому
// что здесь уже два потока.
//
// Тик — 50 мс (20 Гц). Это не кадр монитора. Клиент рисует чаще и между
// снимками достраивает положения сам.
//
// Что происходит на каждом тике, строго в этом порядке:
//   1. Разобрать список pending: закрытые выкинуть, получивших id переложить
//      в sessions, молчащих дольше 10 секунд закрыть.
//   2. game.tick(0.05). Каждая смерть пишется в records.txt и уходит как DIED.
//      Сессия при этом остаётся: игрок ещё на связи и может прислать JOIN.
//   3. Выкинуть из sessions тех, чей weak_ptr уже протух (сокет закрыли).
//   4. Снимок мира — в UDP всем, кто уже прислал верный жетон.
//
// Запуск: agar_server [tcp-порт] [udp-порт]
// По умолчанию 9002 и 9003. Нечисло и значение вне 1..65535 заменяются на порт по умолчанию.
// Строки запуска печатаются в терминал и дописываются в agar_server.log рядом с exe.

#include <boost/asio.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "game.h"
#include "journal.h"
#include "paths.h"
#include "protocol.h"
#include "records.h"
#include "tcp_session.h"
#include "udp_server.h"

namespace net = boost::asio;
using tcp = net::ip::tcp;
using boost::system::error_code;

namespace {

constexpr std::chrono::seconds kJoinTimeout{10};

uint16_t parsePort(const char* text, uint16_t fallback)
{
    try {
        const int value = std::stoi(text);
        if (value < 1 || value > 65535)
            return fallback;
        return static_cast<uint16_t>(value);
    } catch (...) {
        return fallback;
    }
}

// Та же строка и в файл, и в терминал. Файл остаётся после закрытия окна,
// терминал нужен, пока сервер ещё смотрят при запуске.
void announce(const std::string& text)
{
    journal::write(text);
    // flush, а не просто '\n': если вывод перенаправлен в файл или канал,
    // строка иначе останется в буфере до конца процесса.
    std::cout << text << std::endl;
}

}  // namespace

int main(int argc, char** argv)
{
    const uint16_t tcpPort = argc > 1 ? parsePort(argv[1], 9002) : 9002;
    const uint16_t udpPort = argc > 2 ? parsePort(argv[2], 9003) : 9003;
    journal::open(executableDirectory() / "agar_server.log");

    try {
        net::io_context ioc;
        Game game;
        Records records(executableDirectory() / "records.txt");
        auto udp = std::make_shared<UdpServer>(ioc, udpPort);
        udp->start();

        // Сессии, которые уже получили id, и те, что ещё не прислали JOIN.
        // Вторые нельзя держать вечно: это открытый сокет без игрока.
        std::unordered_map<uint32_t, std::weak_ptr<TcpSession>> sessions;
        std::vector<std::shared_ptr<TcpSession>> pending;

        tcp::acceptor acceptor(ioc, tcp::endpoint(tcp::v4(), tcpPort));
        std::function<void()> doAccept;
        doAccept = [&]() {
            acceptor.async_accept([&](error_code error, tcp::socket socket) {
                if (!error) {
                    auto session = std::make_shared<TcpSession>(std::move(socket), *udp, game, records);
                    pending.push_back(session);
                    session->start();
                }
                if (error != net::error::operation_aborted)
                    doAccept();
            });
        };
        doAccept();

        net::steady_timer timer(ioc);
        std::function<void()> tick;
        tick = [&]() {
            timer.expires_after(std::chrono::milliseconds(50));
            timer.async_wait([&](error_code error) {
                if (error)
                    return;

                const auto now = std::chrono::steady_clock::now();
                for (auto it = pending.begin(); it != pending.end();) {
                    if (!(*it)->isOpen()) {
                        it = pending.erase(it);
                        continue;
                    }
                    const uint32_t id = (*it)->playerId();
                    if (id != 0) {
                        sessions[id] = *it;
                        it = pending.erase(it);
                        continue;
                    }
                    // JOIN так и не пришёл. Таблицу рекордов можно запросить и
                    // без входа, поэтому таймаут отсчитывается от открытия сокета.
                    if (now - (*it)->startedAt() > kJoinTimeout) {
                        (*it)->close();
                        it = pending.erase(it);
                        continue;
                    }
                    ++it;
                }

                for (const DeathEvent& death : game.tick(0.05f)) {
                    records.submit(death.name, death.score);
                    const auto it = sessions.find(death.id);
                    if (it == sessions.end())
                        continue;
                    // Сессию не выбрасываем. Игрок ещё на связи и может прислать
                    // новый JOIN. Если стереть её здесь, следующая смерть уже
                    // некому будет сообщить MSG_DIED.
                    if (auto session = it->second.lock())
                        session->send(protocol::make_died(death.id));
                }

                for (auto it = sessions.begin(); it != sessions.end();) {
                    if (it->second.expired())
                        it = sessions.erase(it);
                    else
                        ++it;
                }

                const protocol::StateMsg state = game.snapshot();
                udp->broadcast(protocol::make_state(state.players, state.food));
                tick();
            });
        };
        tick();

        announce("Agar server TCP " + std::to_string(tcpPort) + " UDP " + std::to_string(udpPort));
        announce("Records: " + (executableDirectory() / "records.txt").string());
        ioc.run();
    } catch (const std::exception& error) {
        journal::write(error.what());
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
