#pragma once
#include <boost/asio.hpp>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "game.h"
#include "udp_server.h"

namespace net = boost::asio;
using tcp = net::ip::tcp;

class TcpSession : public std::enable_shared_from_this<TcpSession>
{
public:
    using DiedHandler = std::function<void(uint32_t)>;

    TcpSession(tcp::socket sock, UdpServer &udp, Game &game);
    void start();
    void close();
    void send(std::vector<uint8_t> data);

    uint32_t playerId() const { return playerId_; }
    bool isOpen() const { return sock_.is_open(); }

private:
    tcp::socket sock_;
    UdpServer &udp_;
    Game &game_;
    uint32_t playerId_ = 0;
    uint8_t hdr_[3]{};
    std::vector<uint8_t> body_;

    void doReadHeader();
    void doReadBody(uint8_t type, uint16_t len);
};
