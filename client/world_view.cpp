#include "world_view.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace {

sf::String fromUtf8(const std::string& text)
{
    return sf::String::fromUtf8(text.begin(), text.end());
}

float lerp(float from, float to, float alpha)
{
    return from + (to - from) * alpha;
}

// Клетки одного игрока в снимке не имеют собственного id, только id игрока.
// Сопоставление жадное и локальное. Для каждой клетки нового снимка ищем
// ближайшую ещё не занятую клетку того же id в старом. used[i] не даёт
// двум новым кругам сесть на один старый. Если пара не нашлась (клеток
// стало больше после деления), координата берётся из нового снимка как есть:
// тянуть осколок из (0, 0) или из чужого игрока было бы хуже скачка.
// alpha = 0 рисует старый снимок, alpha = 1 — новый, между ними — прямая.
protocol::StateMsg blend(const protocol::StateMsg& previous, const protocol::StateMsg& latest, float alpha)
{
    protocol::StateMsg result;
    std::vector<bool> used(previous.players.size(), false);
    result.players.reserve(latest.players.size());
    for (const protocol::PlayerState& cell : latest.players) {
        int best = -1;
        float bestDistance = 1.0e30f;
        for (std::size_t i = 0; i < previous.players.size(); ++i) {
            if (used[i] || previous.players[i].id != cell.id)
                continue;
            const float distance = std::hypot(previous.players[i].x - cell.x,
                                              previous.players[i].y - cell.y);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = static_cast<int>(i);
            }
        }

        protocol::PlayerState drawn = cell;
        if (best >= 0) {
            used[static_cast<std::size_t>(best)] = true;
            const protocol::PlayerState& from = previous.players[static_cast<std::size_t>(best)];
            drawn.x = lerp(from.x, cell.x, alpha);
            drawn.y = lerp(from.y, cell.y, alpha);
            drawn.radius = lerp(from.radius, cell.radius, alpha);
        }
        result.players.push_back(std::move(drawn));
    }

    std::map<uint32_t, protocol::FoodState> previousFood;
    for (const protocol::FoodState& piece : previous.food)
        previousFood.emplace(piece.id, piece);

    result.food.reserve(latest.food.size());
    for (const protocol::FoodState& piece : latest.food) {
        protocol::FoodState drawn = piece;
        const auto it = previousFood.find(piece.id);
        if (it != previousFood.end()) {
            drawn.x = lerp(it->second.x, piece.x, alpha);
            drawn.y = lerp(it->second.y, piece.y, alpha);
        }
        result.food.push_back(drawn);
    }
    return result;
}

}  // namespace

WorldView::WorldView()
{
    // Сначала системный шрифт текущей ОС. Чужие пути SFML пишет в stderr,
    // поэтому linux-шрифты стоят после Windows, а не наоборот.
    const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    for (const char* path : candidates) {
        if (m_font.openFromFile(path)) {
            m_fontOk = true;
            break;
        }
    }
}

sf::Color WorldView::colorFor(uint32_t id)
{
    static const sf::Color palette[] = {
        {231, 76, 60},  {46, 204, 113}, {52, 152, 219}, {241, 196, 15},
        {155, 89, 182}, {26, 188, 156}, {230, 126, 34}, {149, 165, 166},
    };
    return palette[id % 8];
}

void WorldView::pushSnapshot(const protocol::StateMsg& state)
{
    m_previous = std::move(m_latest);
    m_latest = state;
    m_previousAt = m_latestAt;
    m_latestAt = m_clock.getElapsedTime();
    m_hasPrevious = m_hasLatest;
    m_hasLatest = true;
}

protocol::StateMsg WorldView::interpolated() const
{
    if (!m_hasLatest)
        return {};
    if (!m_hasPrevious)
        return m_latest;

    const float previous = m_previousAt.asSeconds();
    const float current = m_latestAt.asSeconds();
    const float interval = std::max(0.05f, current - previous);
    // Рисуем не «прямо сейчас», а на один интервал раньше. К этому моменту
    // оба соседних снимка уже получены, и между ними можно провести прямую.
    const float renderAt = m_clock.getElapsedTime().asSeconds() - interval;
    float alpha = 1.f;
    if (current > previous)
        alpha = std::clamp((renderAt - previous) / (current - previous), 0.f, 1.f);
    return blend(m_previous, m_latest, alpha);
}

void WorldView::update(uint32_t myId, float viewRatio)
{
    m_render = interpolated();
    m_myId = myId;

    // Центр масс, а не последняя клетка в списке. После деления камера
    // остаётся между частями, а не прыгает на осколок.
    float weightX = 0.f;
    float weightY = 0.f;
    float weight = 0.f;
    for (const protocol::PlayerState& cell : m_render.players) {
        if (cell.id != myId)
            continue;
        const float mass = cell.radius * cell.radius;
        weightX += cell.x * mass;
        weightY += cell.y * mass;
        weight += mass;
    }
    if (weight > 0.f) {
        m_myPos = {weightX / weight, weightY / weight};
        m_myRadius = std::sqrt(weight);
    }

    // Чем больше своя масса, тем шире обзор: 10 единиц окна на единицу радиуса,
    // но не уже 700 и не шире 2400. Иначе мелкая клетка не видела бы еду вокруг,
    // а огромная занимала бы весь экран и прятала карту.
    // viewRatio = высота/ширина окна. Ширина камеры — size, высота — size * ratio,
    // поэтому круг на экране остаётся кругом, а не растягивается в эллипс.
    const float size = std::clamp(700.f + m_myRadius * 10.f, 700.f, 2400.f);
    m_camera.setCenter(m_myPos);
    m_camera.setSize({size, size * viewRatio});
}

void WorldView::draw(sf::RenderTarget& target, bool dead, const theme::Palette& colors,
                     const sf::String& deathText) const
{
    target.setView(m_camera);

    sf::RectangleShape border({protocol::WORLD_SIZE, protocol::WORLD_SIZE});
    border.setFillColor(colors.worldBg);
    border.setOutlineThickness(6.f);
    border.setOutlineColor(colors.worldBorder);
    target.draw(border);

    for (const protocol::FoodState& piece : m_render.food) {
        sf::CircleShape circle(protocol::FOOD_RADIUS);
        circle.setOrigin({protocol::FOOD_RADIUS, protocol::FOOD_RADIUS});
        circle.setPosition({piece.x, piece.y});
        circle.setFillColor(colorFor(piece.id));
        target.draw(circle);
    }

    for (const protocol::PlayerState& player : m_render.players) {
        sf::CircleShape circle(player.radius);
        circle.setOrigin({player.radius, player.radius});
        circle.setPosition({player.x, player.y});
        circle.setFillColor(colorFor(player.id));
        circle.setOutlineThickness(4.f);
        circle.setOutlineColor(player.id == m_myId ? colors.selfOutline
                                                   : sf::Color(0, 0, 0, 60));
        target.draw(circle);

        if (m_fontOk && !player.name.empty()) {
            const unsigned int charSize =
                static_cast<unsigned int>(std::clamp(player.radius * 0.6f, 12.f, 40.f));
            sf::Text label(m_font, fromUtf8(player.name), charSize);
            label.setFillColor(colors.text);
            const auto bounds = label.getLocalBounds();
            label.setOrigin(bounds.position + bounds.size / 2.f);
            label.setPosition({player.x, player.y});
            target.draw(label);
        }
    }

    if (dead && m_fontOk) {
        // Строка смерти длинная на обоих языках, поэтому кегль меньше имени клетки.
        sf::Text label(m_font, deathText, 28);
        label.setFillColor(colors.danger);
        const auto bounds = label.getLocalBounds();
        label.setOrigin(bounds.position + bounds.size / 2.f);
        label.setPosition(m_camera.getCenter());
        target.draw(label);
    }

    // Живой топ рисуется в пикселях окна, а не в координатах мира.
    // Камеру запоминаем и на время текста ставим вид по умолчанию:
    // иначе подписи уехали бы вместе с клеткой и оказались за экраном.
    // Сумма очков — по одинаковому id. Это не records.txt: постоянная таблица
    // приходит отдельным экраном и переживает смерть.
    const sf::View worldView = target.getView();
    target.setView(target.getDefaultView());
    if (m_fontOk) {
        std::map<uint32_t, std::pair<std::string, uint32_t>> board;
        for (const protocol::PlayerState& player : m_render.players) {
            auto& row = board[player.id];
            row.first = player.name;
            row.second += player.score;
        }

        std::vector<std::pair<uint32_t, std::pair<std::string, uint32_t>>> rows(board.begin(), board.end());
        std::sort(rows.begin(), rows.end(),
                  [](const auto& a, const auto& b) { return a.second.second > b.second.second; });

        float y = 15.f;
        for (std::size_t i = 0; i < rows.size() && i < 5; ++i) {
            const auto& row = rows[i];
            sf::Text label(m_font,
                           fromUtf8(row.second.first) + sf::String(": ") + std::to_string(row.second.second),
                           22);
            label.setFillColor(row.first == m_myId ? colors.leaderSelf : colors.leaderText);
            label.setPosition({20.f, y});
            target.draw(label);
            y += 28.f;
        }
    }
    target.setView(worldView);
}
