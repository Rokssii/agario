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

    if (auto)


}