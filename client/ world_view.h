#pragma once

#include <SFML/Graphics.hpp>
#include <cstdint>

#include "protocol.h"

class WorldView
{
    public:
          WorldView();



          void update(const protocol::StateMsg& state, uint32_t myId, float viewratio);

           void draw(sf::RenderTarget& target, bool dead);


    private:
         static sf::Color colorFor(uint32_t id);
         
         sf::View m_camera;
         sf::Font m_font;
         bool m_font0k = false;

         protocol::StateMsg m_lastState;
         uint32_t m_myId = 0;
         sf::Vector2f m_myPos{protocol::WORLD_SIZE / 2.f, protocol::WORLD_SIZE / 2.f};
         float m_myRadius = 30.f;

};