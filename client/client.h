#pragma once

#include <SFML/Network/Dns.hpp>
#include <SFML/Network/TcpSocket.hpp>
#include <string> 
#include <vector>

class Client
{
    public:
    Client(const std::string& host, unsigned short port);
    ~Client();

    void connect();

    void send(const std::string& message);

    std::vector<std::string> receive();

    bool isConnected() const;
    
    private:
    void poll();

    std::string     m_host;
    unsigned short  m_port:
    sf::IpAddress   m_address;
    sf::TcpSocket   m_socket;
    std::string     m_buffer;
    bool            m_connected;


};
