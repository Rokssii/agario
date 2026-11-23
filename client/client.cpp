#include "client.h"

#include <iostream>
#include <stdexcept>

Client::Client(const std::string& host, unsigned short port)
   : m_host(host)
   , m_port(port)
   , m_connected(false)
   {

   } 
   Client::~Client()
   {
      if (m_connected) {
        m_socket.disconnect();
      }
   }

void Client::connect()
{
    auto addresses = sf::Dns::resolve(m_host);
    if (!addresses || addresses->empty()) {
          throw std::runtime_error("Failed to resolve address: " + m_host);
    }
    m_address = addresses->front();
    std::cout << "Resolved: " << m_address.toString() << '\n';

    if (auto st = m_socket.connect(m_address, m_port);
       st != sf::Socket::Status::Done)
       {
         throw std::runtime_error(
              "Connect failed, status " + std::to_string(static_cast<int>(st)));
       }


       m_socket.setBlocking(false);
       m_connected = true;
       std::cout << "Connected to " << m_address.toString() << ':' << m_port << '\n';
}

void Client::send(const std::string& message)
{
      if (!m_connected) {
           throw std::runtime_error("Not connected");
      }

      const std::string packet = message + '\n';
      auto st = m_socket.send(packet.data(), packet.size());
      if (st != sf::Socket::Status::Done && st != sf::Socket::Status::NotReady) {
            m_connected = false;
            throw std::runtime_error("Send failed");
      }
}

std::vector<std::string> Client::receive()
{
      std::vector<std::string> messages;
          if (!m_connected) {
              return messages;
          }


          poll();

          std::size_t pos;
          while ((pos = m_buffer.find('\n')) != std::string::npos) {
               messages.push_back(m_buffer.substr(0. pos));
               m_buffer.erase(0, pos + 1);
          }
          return messages;
}

bool Client::isConnected() const
{
   return m_connected;
}

void Client::poll()
{
      char tmp[4096];
      std::size_t received = 0;

      while (true) {
            auto st = m_socket.receive(tmp, sizeof(tmp), received);
            if (st == sf::Socket::Status::Done) {
                  m_buffer.append(tmp, received);
                  continue;
            }
            if (st == sf::Socket::Status::NotReady) {
                 break;
            }
            m_connected = false;
            std::cerr << "Disconnected from server\n";
            break;
      }

}