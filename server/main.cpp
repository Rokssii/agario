#include <boost/asio.hpp>
#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <vector>

#include "game.h"
#include "protocol.h"
#include "tcp_session.h"
#include "udp_server.h"

namespace net = boost::asio;
using tcp = net::ip::tcp;
using boost::system::error_code;

int main()
{
    const uint16_t tcpPort = 9002;
    const uint16_t udpPort = 9003;

    try
    {
        net::io_context ioc;
        Game game;
        auto udp = std::make_shared<UdpServer>(ioc, udpPort);
        udp->start();

        std::unordered_map<uint32_t, std::weak_ptr<TcpSession>> sessions;
        std::vector<std::shared_ptr<TcpSession>> pending;

        tcp::acceptor acceptor(ioc, tcp::endpoint(tcp::v4(), tcpPort));
        std::function<void()> doAccept;
        doAccept = [&]()
        {
            acceptor.async_accept([&](error_code ec, tcp::socket sock)
                                  {
                if (!ec)
                {
                    auto session = std::make_shared<TcpSession>(std::move(sock), *udp, game);
                    pending.push_back(session);
                    session->start();
                }
                if (ec != net::error::operation_aborted)
                    doAccept(); });
        };
        doAccept();

        net::steady_timer timer(ioc);
        std::function<void()> tick;
        tick = [&]()
        {
            timer.expires_after(std::chrono::milliseconds(50));
            timer.async_wait([&](error_code ec)
                             {
                if (ec)
                    return;

                for (auto it = pending.begin(); it != pending.end();)
                {
                    if (!(*it)->isOpen())
                    {
                        it = pending.erase(it);
                        continue;
                    }
                    const uint32_t id = (*it)->playerId();
                    if (id != 0)
                    {
                        sessions[id] = *it;
                        it = pending.erase(it);
                    }
                    else
                    {
                        ++it;
                    }
                }

                for (uint32_t id : game.tick(0.05f))
                {
                    auto it = sessions.find(id);
                    if (it != sessions.end())
                    {
                        if (auto session = it->second.lock())
                            session->send(protocol::make_died(id));
                        sessions.erase(it);
                    }
                    udp->unregisterClient(id);
                }

                for (auto it = sessions.begin(); it != sessions.end();)
                {
                    if (it->second.expired())
                        it = sessions.erase(it);
                    else
                        ++it;
                }

                const auto state = game.snapshot();
                udp->broadcast(protocol::make_state(state.players, state.food));
                tick(); });
        };
        tick();

        std::cout << "Agar server TCP " << tcpPort << " UDP " << udpPort << '\n';
        ioc.run();
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
