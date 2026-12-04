#include "world_view.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace
{
sf::String fromUtf8(const std::string& s)
{
    return sf::String::fromUtf8(s.begin(), s.end());
}
}

WorldView::WorldView()
{
    const char* candidates[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "C:/Windows/Fonts/arial.ttf",
    };
    for (const char* path : candidates)
        if (m_font.openFromFile(path))
        {
            m_fontOk = true;
            break;
        }
}

sf::Color WorldView::colorFor(uint32_t id)
{
    static const sf::Color palette[] = {
        {231, 76, 60},   {46, 204, 113},  {52, 152, 219},  {241, 196, 15},
        {155, 89, 182},  {26, 188, 156},  {230, 126, 34},  {149, 165, 166},
    };
    return palette[id % 8];
}

void WorldView::update(const protocol::StateMsg& state, uint32_t myId, float viewRatio)
{
    m_lastState = state;
    m_myId = myId;

    for (const auto& p : state.players)
        if (p.id == myId)
        {
            m_myPos = {p.x, p.y};
            m_myRadius = p.radius;
        }

    // камера отъезжает с ростом шара
    float size = std::clamp(700.f + m_myRadius * 10.f, 700.f, 2400.f);
    m_camera.setCenter(m_myPos);
    m_camera.setSize({size, size * viewRatio});
}

void WorldView::draw(sf::RenderTarget& target, bool dead)
{
    target.setView(m_camera);

    // мир
    sf::RectangleShape border({protocol::WORLD_SIZE, protocol::WORLD_SIZE});
    border.setFillColor(sf::Color(26, 30, 38));
    border.setOutlineThickness(6.f);
    border.setOutlineColor(sf::Color(90, 100, 120));
    target.draw(border);

    // еда
    for (const auto& f : m_lastState.food)
    {
        sf::CircleShape c(9.f);
        c.setOrigin({9.f, 9.f});
        c.setPosition({f.x, f.y});
        c.setFillColor(colorFor(f.id));
        target.draw(c);
    }

    // игроки
    for (const auto& p : m_lastState.players)
    {
        sf::CircleShape c(p.radius);
        c.setOrigin({p.radius, p.radius});
        c.setPosition({p.x, p.y});
        c.setFillColor(colorFor(p.id));
        c.setOutlineThickness(4.f);
        c.setOutlineColor(p.id == m_myId ? sf::Color::White
                                         : sf::Color(0, 0, 0, 60));
        target.draw(c);

        if (m_fontOk && !p.name.empty())
        {
            unsigned int charSize =
                static_cast<unsigned int>(std::clamp(p.radius * 0.6f, 12.f, 40.f));
            sf::Text t(m_font, fromUtf8(p.name), charSize);
            t.setFillColor(sf::Color::White);
            auto b = t.getLocalBounds();
            t.setOrigin(b.position + b.size / 2.f);
            t.setPosition({p.x, p.y});
            target.draw(t);
        }
    }

    if (dead && m_fontOk)
    {
        static const std::string deathMsg = "Вас съели! Ожидаем возрождение...";
        sf::Text t(m_font, fromUtf8(deathMsg), 36);
        t.setFillColor(sf::Color(255, 90, 90));
        auto b = t.getLocalBounds();
        t.setOrigin(b.position + b.size / 2.f);
        t.setPosition(m_camera.getCenter());
        target.draw(t);
    }

    // табло: топ игроков в углу экрана
    const sf::View worldView = target.getView();
    target.setView(target.getDefaultView());
    if (m_fontOk)
    {
        std::map<uint32_t, std::pair<std::string, uint32_t>> board;
        for (const auto& p : m_lastState.players)
        {
            auto& e = board[p.id];
            e.first = p.name;
            e.second += p.score;
        }

        std::vector<std::pair<uint32_t, std::pair<std::string, uint32_t>>> rows(
            board.begin(), board.end());
        std::sort(rows.begin(), rows.end(),
            [](const auto& a, const auto& b) { return a.second.second > b.second.second; });

        float y = 15.f;
        for (std::size_t i = 0; i < rows.size() && i < 5; ++i)
        {
            const auto& r = rows[i];
            sf::Text t(m_font,
                       fromUtf8(r.second.first) + L": " + std::to_string(r.second.second),
                       22);
            t.setFillColor(r.first == m_myId ? sf::Color::Yellow
                                             : sf::Color(220, 220, 220));
            t.setPosition({20.f, y});
            target.draw(t);
            y += 28.f;
        }
    }
    target.setView(worldView);
}
