#include "client.h"

#include <iostream>
#include <stdexcept>
#include <optional>

#include <SFML/Network/Dns.hpp>

#include "protocol.h"

Client::Client(const std::string &host, unsigned short tcpPort, unsigned short udpPort)
    : m_host(host), m_tcpPort(tcpPort), m_udpPort(udpPort), m_connected(false)
{
      m_udpSocket.setBlocking(false);
}

Client::~Client()

{
      if (m_connected)
      {
            m_socket.disconnect();
      }
}

void Client::connect()
{
      auto addresses = sf::Dns::resolve(m_host);
      if (!addresses || addresses->empty())
      {
            throw std::runtime_error("Failed to resolve address: " + m_host);
      }
      m_address = addresses->front();
      std::cout << "Resolved: " << m_address->toString() << '\n';

      auto st = m_socket.connect(*m_address, m_tcpPort, sf::seconds(5));
      if (st != sf::Socket::Status::Done)
      {
            throw std::runtime_error(
                "Connect failed, status " + std::to_string(static_cast<int>(st)));
      }

      m_socket.setBlocking(false);
      m_connected = true;
      std::cout << "Connected to " << m_address->toString() << ':' << m_tcpPort << '\n';
}

void Client::send(const std::vector<uint8_t> &frame)
{
      if (!m_connected)
      {
            throw std::runtime_error("Not connected");
      }

      const char *data = reinterpret_cast<const char *>(frame.data());
      std::size_t total = 0;
      while (total < frame.size())
      {
            std::size_t sent = 0;
            auto st = m_socket.send(data + total, frame.size() - total, sent);
            if (st == sf::Socket::Status::Done || st == sf::Socket::Status::Partial)
            {
                  total += sent;
                  continue;
            }
            m_connected = false;
            throw std::runtime_error("Send falied");
      }
}
void Client::sendJoin(const std::string &name)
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


void Client::sendUdpHello(uint32_t id)
{
      unsigned char buf[4];
      for (int i = 0; i < 4; ++i)
            buf[i] = uint8_t(id >> (8 * i));
      if (!m_address)
            return;
      m_udpSocket.send(buf, 4, *m_address, m_udpPort);
}

std::vector<Message> Client::receive()
{
      std::vector<Message> messages;
      if (!m_connected)
            return messages;

      pollTcp();

      uint8_t type;
      std::vector<uint8_t> payload;
      while (protocol::extractFrame(m_buffer, type, payload))
      {
            messages.push_back({type, std::move(payload)});
      }
      return messages;
}

std::vector<Message> Client::receiveUdp()
{
      std::vector<Message> messages;
      std::size_t received = 0;
      std::optional<sf::IpAddress> from;
      unsigned short port = 0;

      while (true)
      {
            auto st = m_udpSocket.receive(m_udpBuf, sizeof(m_udpBuf), received, from, port);
            if (st != sf::Socket::Status::Done)
                  break;

            std::string datagram(m_udpBuf, received);

            uint8_t type;
            std::vector<uint8_t> payload;
            while (protocol::extractFrame(datagram, type, payload))
            {
                  messages.push_back({type, std::move(payload)});
            }
      }
      return messages;
}

bool Client::isConnected() const
{
      return m_connected;
}

void Client::pollTcp()
{
      char tmp[4096];
      std::size_t received = 0;

      while (true)
      {
            auto st = m_socket.receive(tmp, sizeof(tmp), received);
            if (st == sf::Socket::Status::Done)
            {
                  m_buffer.append(tmp, received);
                  continue;
            }
            if (st == sf::Socket::Status::NotReady)
                  break;
            m_connected = false;
            std::cerr << "Disconnected from server\n";
            break;
      }
}
