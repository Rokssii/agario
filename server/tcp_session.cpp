#include "tcp_session.h"

#include "protocol.h"

#include <cstring>

using boost::system::error_code;

TcpSession::TcpSession(tcp::socket sock, UdpServer &udp, Game &game)
    : sock_(std::move(sock)), udp_(udp), game_(game)
{
}

void TcpSession::start()
{
    doReadHeader();
}

void TcpSession::close()
{
    if (playerId_ != 0)
    {
        udp_.unregisterClient(playerId_);
        game_.leave(playerId_);
        playerId_ = 0;
    }
    error_code ec;
    sock_.close(ec);
}

void TcpSession::send(std::vector<uint8_t> data)
{
    if (!sock_.is_open() || data.empty())
        return;
    auto self = shared_from_this();
    auto buf = std::make_shared<std::vector<uint8_t>>(std::move(data));
    net::async_write(
        sock_,
        net::buffer(*buf),
        [self, buf](error_code ec, std::size_t)
        {
            if (ec)
                self->close();
        });
}

void TcpSession::doReadHeader()
{
    auto self = shared_from_this();
    net::async_read(
        sock_,
        net::buffer(hdr_, 3),
        [self](error_code ec, std::size_t)
        {
            if (ec)
            {
                self->close();
                return;
            }
            uint8_t type = self->hdr_[0];
            uint16_t len = uint16_t(self->hdr_[1] | (self->hdr_[2] << 8));
            if (len > 1024)
            {
                self->close();
                return;
            }
            self->doReadBody(type, len);
        });
}

void TcpSession::doReadBody(uint8_t type, uint16_t len)
{
    body_.resize(len);
    auto self = shared_from_this();
    auto onBody = [self, type](error_code ec, std::size_t)
    {
        if (ec)
        {
            self->close();
            return;
        }

        if (type == protocol::MSG_JOIN)
        {
            protocol::JoinMsg msg;
            if (protocol::parse_join(self->body_, msg))
            {
                if (self->playerId_ != 0)
                {
                    self->game_.leave(self->playerId_);
                    self->udp_.unregisterClient(self->playerId_);
                }
                self->playerId_ = self->game_.join(std::move(msg.name), self->playerId_);
                self->send(protocol::make_welcome(self->playerId_));
            }
        }
        else if (type == protocol::MSG_INPUT)
        {
            protocol::InputMsg msg;
            if (self->playerId_ != 0 && protocol::parse_input(self->body_, msg))
                self->game_.setTarget(self->playerId_, msg.x, msg.y);
        }
        else if (type == protocol::MSG_SPLIT)
        {
            if (self->playerId_ != 0)
                self->game_.split(self->playerId_);
        }
        else if (type == protocol::MSG_LEAVE)
        {
            self->close();
            return;
        }

        self->doReadHeader();
    };

    net::async_read(sock_, net::buffer(body_), onBody);
}
