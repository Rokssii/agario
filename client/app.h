#pragma once

#include <SFML/Graphics.hpp>
#include <cstdint>
#include <string>

#include "client.h"
#include "protocol.h"
#include "world_view.h"

class App
{
    public:
        App(const std::string& host, unsigned short tcpPort,
            unsigned short udpPort, const std::string& name);
        ~App();
        void run();

        private:
        void handleTcp(const Message& msg);
        void handleUdp(const Message& msg);
        void updateInput();
        void draw();

        Client m_client;
        std::string m_name;
        sf::RenderWindow m_window;
        WorldView m_view;

        protocol::StateMsg m_state;
        uint32_t m_myId = 0;
        bool m_udpRegistered = false;
        bool m_died = false;
        sf::Clock m_inputTimer;
};
