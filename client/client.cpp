#include "client.h"
#include "journal.h"

#include <SFML/Network/Dns.hpp>
#include <SFML/System/Sleep.hpp>
#include <SFML/System/Time.hpp>

#include <chrono>

Client::Client(const std::string& host, unsigned short tcpPort, unsigned short udpPort)
    : m_host(host), m_tcpPort(tcpPort), m_udpPort(udpPort), m_connected(false)
{
    // UDP не должен замораживать кадр, если пакета ещё нет.
    m_udpSocket.setBlocking(false);
}

Client::~Client()
{
    if (m_connected)
        m_socket.disconnect();
}

void Client::setServer(const std::string& host, unsigned short tcpPort, unsigned short udpPort)
{
    m_host = host;
    m_tcpPort = tcpPort;
    m_udpPort = udpPort;
}

void Client::disconnect()
{
    m_socket.disconnect();
    m_connected = false;
    m_buffer.clear();
}

void Client::connect()
{
    // Повторная попытка с экрана меню обязана начать с чистого сокета.
    // Иначе SFML откажется соединяться поверх прошлой ошибки.
    disconnect();

    auto addresses = sf::Dns::resolve(m_host);
    if (!addresses || addresses->empty())
        throw NetError(NetError::Code::Resolve, m_host);

    m_address = addresses->front();
    journal::write("Resolved: " + m_address->toString());

    const auto status = m_socket.connect(*m_address, m_tcpPort, sf::seconds(5));
    if (status != sf::Socket::Status::Done) {
        m_socket.disconnect();
        throw NetError(NetError::Code::Unreachable,
                       m_host + ":" + std::to_string(m_tcpPort));
    }

    m_socket.setBlocking(false);
    m_connected = true;
    journal::write("Connected to " + m_address->toString() + ':' + std::to_string(m_tcpPort));
}

void Client::send(const std::vector<uint8_t>& frame)
{
    // Сокет неблокирующий, поэтому один send может отдать только часть кадра
    // (Partial) или ничего (NotReady). Цикл дописывает хвост. Двадцать пауз
    // по 1 мс — потолок ожидания буфера ОС. Дальше считаем, что канал умер,
    // а не «просто занят»: иначе кадр окна завис бы надолго.
    if (!m_connected)
        throw NetError(NetError::Code::Send, "not connected");

    const char* data = reinterpret_cast<const char*>(frame.data());
    std::size_t total = 0;
    int retries = 0;
    while (total < frame.size()) {
        std::size_t sent = 0;
        const auto status = m_socket.send(data + total, frame.size() - total, sent);
        if (status == sf::Socket::Status::Done || status == sf::Socket::Status::Partial) {
            total += sent;
            retries = 0;
            continue;
        }
        // Неблокирующий сокет иногда отвечает NotReady, это не обрыв.
        // Несколько миллисекунд ожидания дешевле, чем рвать партию.
        if (status == sf::Socket::Status::NotReady && retries < 20) {
            ++retries;
            sf::sleep(sf::milliseconds(1));
            continue;
        }
        m_connected = false;
        throw NetError(NetError::Code::Send, m_host);
    }
}

void Client::sendJoin(const std::string& name)
{
    send(protocol::make_join(name));
}

void Client::sendInput(float x, float y)
{
    send(protocol::make_input(x, y));
}

void Client::sendSplit()
{
    send(protocol::make_split());
}

bool Client::sendUdpHello(uint32_t id, uint32_t token)
{
    unsigned char buffer[8]{};
    for (int i = 0; i < 4; ++i) {
        buffer[i] = static_cast<unsigned char>(id >> (8 * i));
        buffer[4 + i] = static_cast<unsigned char>(token >> (8 * i));
    }
    if (!m_address)
        return false;
    const auto status = m_udpSocket.send(buffer, sizeof(buffer), *m_address, m_udpPort);
    return status == sf::Socket::Status::Done || status == sf::Socket::Status::Partial;
}

std::vector<Message> Client::receive()
{
    std::vector<Message> messages;
    if (!m_connected)
        return messages;

    pollTcp();

    uint8_t type = 0;
    std::vector<uint8_t> payload;
    while (protocol::extractFrame(m_buffer, type, payload))
        messages.push_back(Message{type, std::move(payload)});
    return messages;
}

std::vector<Message> Client::receiveUdp()
{
    std::vector<Message> messages;
    std::size_t received = 0;
    std::optional<sf::IpAddress> from;
    unsigned short port = 0;

    while (true) {
        const auto status = m_udpSocket.receive(m_udpBuf, sizeof(m_udpBuf), received, from, port);
        if (status != sf::Socket::Status::Done)
            break;

        // Датаграмма сама по себе один или несколько кадров. Отдельный
        // буфер, чтобы не смешать её с недочитанным TCP-потоком.
        std::string datagram(m_udpBuf, received);
        uint8_t type = 0;
        std::vector<uint8_t> payload;
        while (protocol::extractFrame(datagram, type, payload))
            messages.push_back(Message{type, std::move(payload)});
    }
    return messages;
}

std::vector<protocol::RecordEntry> Client::requestRecords()
{
    connect();
    try {
        send(protocol::make_records_request());
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (std::chrono::steady_clock::now() < deadline) {
            for (const Message& message : receive()) {
                if (message.type != protocol::MSG_RECORD_LIST)
                    continue;
                protocol::RecordListMsg list;
                if (!protocol::parse_record_list(message.payload, list))
                    continue;
                disconnect();
                return list.rows;
            }
            sf::sleep(sf::milliseconds(10));
        }
    } catch (...) {
        disconnect();
        throw;
    }
    disconnect();
    throw NetError(NetError::Code::Timeout, m_host + ":" + std::to_string(m_tcpPort));
}

bool Client::isConnected() const
{
    return m_connected;
}

void Client::pollTcp()
{
    char temporary[4096];
    std::size_t received = 0;
    while (true) {
        const auto status = m_socket.receive(temporary, sizeof(temporary), received);
        if (status == sf::Socket::Status::Done) {
            m_buffer.append(temporary, received);
            continue;
        }
        if (status == sf::Socket::Status::NotReady)
            break;
        m_connected = false;
        journal::write("Disconnected from server");
        break;
    }
}
