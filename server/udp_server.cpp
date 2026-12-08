#include "udp_server.h"

#include <cstring>

namespace {

uint32_t readLe32(const uint8_t* bytes)
{
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) |
           (static_cast<uint32_t>(bytes[3]) << 24);
}

}  // namespace

UdpServer::UdpServer(net::io_context& ioc, uint16_t port)
    : socket_(ioc, udp::endpoint(udp::v4(), port))
{
}

void UdpServer::start()
{
    doReceive();
}

void UdpServer::authorize(uint32_t id, uint32_t token)
{
    std::lock_guard<std::mutex> lock(mutex_);
    Client& client = clients_[id];
    client.token = token;
    // Старый адрес забываем: после возрождения клиент обязан представиться заново.
    client.hasEndpoint = false;
}

void UdpServer::clear(uint32_t id)
{
    std::lock_guard<std::mutex> lock(mutex_);
    clients_.erase(id);
}

void UdpServer::broadcast(std::vector<uint8_t> packet)
{
    std::vector<udp::endpoint> targets;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        targets.reserve(clients_.size());
        for (const auto& [id, client] : clients_) {
            (void)id;
            if (client.hasEndpoint)
                targets.push_back(client.endpoint);
        }
    }
    if (targets.empty() || packet.empty())
        return;

    // Один shared_ptr на все отправки этого тика.
    // async_send_to не копирует байты сразу: сокет прочитает их, когда очередь
    // ОС освободится. Локальный vector к тому моменту уже уничтожен, и в пакет
    // попал бы мусор. Пока жив хотя бы один колбэк, payload тоже жив.
    // Колбэк пустой: потеря UDP-снимка не ошибка, следующий тик пришлёт новый.
    auto payload = std::make_shared<std::vector<uint8_t>>(std::move(packet));
    auto self = shared_from_this();
    for (const udp::endpoint& endpoint : targets) {
        socket_.async_send_to(net::buffer(*payload), endpoint,
                              [self, payload](error_code, std::size_t) {});
    }
}

void UdpServer::doReceive()
{
    auto self = shared_from_this();
    socket_.async_receive_from(
        net::buffer(recv_), sender_,
        [self](error_code ec, std::size_t count) {
            if (ec == net::error::operation_aborted)
                return;
            // 8 байт: id и жетон, оба little-endian, как и остальной протокол.
            if (!ec && count >= 8) {
                const uint32_t id = readLe32(self->recv_.data());
                const uint32_t token = readLe32(self->recv_.data() + 4);
                std::lock_guard<std::mutex> lock(self->mutex_);
                const auto it = self->clients_.find(id);
                if (it != self->clients_.end() && it->second.token == token && token != 0) {
                    it->second.endpoint = self->sender_;
                    it->second.hasEndpoint = true;
                }
            }
            self->doReceive();
        });
}
