#pragma once

#include <SFML/Graphics.hpp>
#include <cstdint>

#include "protocol.h"

class WorldView
{
    public:
        WorldView();

        void update(const protocol::StateMsg& state, uint32_t myId, float viewRatio);
        void draw(sf::RenderTarget& target, bool dead);

    private:
        static sf::Color colorFor(uint32_t id);

        sf::Font m_font;
        bool m_fontOk = false;

        protocol::StateMsg m_lastState;
        uint32_t m_myId = 0;
        sf::Vector2f m_myPos;
        float m_myRadius = 20.f;

        sf::View m_camera;
};
