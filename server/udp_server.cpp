#include "udp_server.h"

#include <cstring>

UdpServer::UdpServer(net::io_context &ioc, uint16_t port)
    : sock_(ioc, udp::endpoint(udp::v4(), port))
{
}

void UdpServer::start()
{
    doReceive();
}

void UdpServer::registerClient(uint32_t id, udp::endpoint ep)
{
    std::lock_guard<std::mutex> lk(m_);
    clients_[id] = ep;
}

void UdpServer::unregisterClient(uint32_t id)
{
    std::lock_guard<std::mutex> lk(m_);
    clients_.erase(id);
}

void UdpServer::broadcast(std::vector<uint8_t> packet)
{
    std::unordered_map<uint32_t, udp::endpoint> copy;
    {
        std::lock_guard<std::mutex> lk(m_);
        copy = clients_;
    }
    if (copy.empty() || packet.empty())
        return;

    auto payload = std::make_shared<std::vector<uint8_t>>(std::move(packet));
    auto self = shared_from_this();
    for (const auto &[id, ep] : copy)
    {
        sock_.async_send_to(
            net::buffer(*payload),
            ep,
            [self, payload](error_code, std::size_t) {});
    }
}

void UdpServer::doReceive()
{
    auto self = shared_from_this();

    sock_.async_receive_from(
        net::buffer(recv_),
        sender_,
        [self](error_code ec, std::size_t n)
        {
            if (ec == net::error::operation_aborted)
                return;
            if (!ec && n >= 4)
            {
                uint32_t pid = 0;
                std::memcpy(&pid, self->recv_.data(), 4);
                self->registerClient(pid, self->sender_);
            }
            self->doReceive();
        });
}
