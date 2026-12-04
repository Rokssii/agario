#pragma once

#include <SFML/Network.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct Message
{
    uint8_t type;
    std::vector<uint8_t> payload;
};

class Client
{
public:
    Client(const std::string &host, unsigned short tcpPort, unsigned short udpPort);
    ~Client();

    void connect();

    void send(const std::vector<uint8_t> &frame);
    void sendJoin(const std::string &name);
    void sendInput(float x, float y);
    void sendSplit();


    void sendUdpHello(uint32_t id);
    std::vector<Message> receive();
    std::vector<Message> receiveUdp();
    bool isConnected() const;

private:
    void pollTcp();

    std::string m_host;
    unsigned short m_tcpPort, m_udpPort;
    std::optional<sf::IpAddress> m_address;
    sf::TcpSocket m_socket;
    sf::UdpSocket m_udpSocket;
    std::string m_buffer;
    char m_udpBuf[65536];
    bool m_connected;
};
