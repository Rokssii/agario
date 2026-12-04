#include "game.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
constexpr float kStartRadius = 20.f;
constexpr float kFoodRadius = 6.f;
constexpr float kBaseSpeed = 160.f;
constexpr float kEatRatio = 1.1f;
constexpr std::size_t kFoodTarget = 150;
constexpr float kSplitMinRadius = 36.f;  // меньше — делиться нельзя
constexpr float kSplitBoost = 320.f;     // стартовая скорость отлетевшей клетки
constexpr float kMergeCooldown = 8.f;    // секунд до слияния клеток
constexpr std::size_t kMaxCells = 8;

std::mt19937 &rng()
{
    static std::mt19937 gen{std::random_device{}()};
    return gen;
}
}

uint32_t Game::join(std::string name, uint32_t forcedId)
{
    if (name.empty())
        name = "Player";
    if (name.size() > protocol::MAX_NAME_LEN)
        name.resize(protocol::MAX_NAME_LEN);

    Player p;
    p.id = forcedId != 0 ? forcedId : nextPlayerId_++;
    if (p.id >= nextPlayerId_)
        nextPlayerId_ = p.id + 1;
    p.name = std::move(name);
    Cell c;
    c.x = randCoord();
    c.y = randCoord();
    c.radius = kStartRadius;
    p.cells.push_back(c);
    players_.emplace(p.id, std::move(p));

    if (food_.size() < kFoodTarget)
        spawnFood(kFoodTarget - food_.size());

    return p.id;
}

void Game::leave(uint32_t id)
{
    players_.erase(id);
}

void Game::setTarget(uint32_t id, float x, float y)
{
    auto it = players_.find(id);
    if (it == players_.end())
        return;
    const float len = std::sqrt(x * x + y * y);
    if (len < 0.01f)
        return;
    it->second.dirX = x / len;
    it->second.dirY = y / len;
    it->second.hasTarget = true;
}

void Game::split(uint32_t id)
{
    auto it = players_.find(id);
    if (it == players_.end() || it->second.cells.size() >= kMaxCells)
        return;
    Player &p = it->second;

    auto big = std::max_element(p.cells.begin(), p.cells.end(),
        [](const Cell &a, const Cell &b) { return a.radius < b.radius; });
    if (big->radius < kSplitMinRadius)
        return;

    Cell c = *big;
    c.radius = big->radius / std::sqrt(2.f);
    big->radius = c.radius;
    c.vx = p.dirX * kSplitBoost;
    c.vy = p.dirY * kSplitBoost;
    c.mergeCd = kMergeCooldown;
    big->mergeCd = kMergeCooldown;
    p.cells.push_back(c);
}

std::vector<uint32_t> Game::tick(float dt)
{
    std::vector<uint32_t> dead;

    // движение всех клеток
    for (auto &[id, p] : players_)
    {
        for (Cell &c : p.cells)
        {
            const float speed = kBaseSpeed * (kStartRadius / c.radius);
            c.x += p.dirX * speed * dt + c.vx * dt;
            c.y += p.dirY * speed * dt + c.vy * dt;
            c.vx *= std::max(0.f, 1.f - 3.f * dt);
            c.vy *= std::max(0.f, 1.f - 3.f * dt);
            c.x = std::clamp(c.x, c.radius, protocol::WORLD_SIZE - c.radius);
            c.y = std::clamp(c.y, c.radius, protocol::WORLD_SIZE - c.radius);
            if (c.mergeCd > 0.f)
                c.mergeCd -= dt;
        }
    }

    // слияние своих клеток
    for (auto &[id, p] : players_)
    {
        for (std::size_t i = 0; i + 1 < p.cells.size(); ++i)
        {
            for (std::size_t j = i + 1; j < p.cells.size();)
            {
                Cell &a = p.cells[i];
                Cell &b = p.cells[j];
                const float d = std::hypot(a.x - b.x, a.y - b.y);
                if (a.mergeCd <= 0.f && b.mergeCd <= 0.f &&
                    d < std::max(a.radius, b.radius))
                {
                    a.radius = std::sqrt(a.radius * a.radius + b.radius * b.radius);
                    a.mergeCd = 0.f;
                    p.cells.erase(p.cells.begin() + j);
                }
                else
                    ++j;
            }
        }
    }

    // еда
    for (auto &[id, p] : players_)
    {
        for (Cell &c : p.cells)
        {
            for (auto fit = food_.begin(); fit != food_.end();)
            {
                const float d = std::hypot(c.x - fit->x, c.y - fit->y);
                if (d < c.radius)
                {
                    c.radius = std::sqrt(c.radius * c.radius + kFoodRadius * kFoodRadius);
                    fit = food_.erase(fit);
                }
                else
                    ++fit;
            }
        }
    }

    // кто кого
    for (auto ait = players_.begin(); ait != players_.end(); ++ait)
    {
        for (auto bit = players_.begin(); bit != players_.end(); ++bit)
        {
            if (ait == bit)
                continue;
            Player &a = ait->second;
            Player &b = bit->second;
            for (std::size_t bi = 0; bi < b.cells.size();)
            {
                bool eaten = false;
                for (Cell &ac : a.cells)
                {
                    Cell &bc = b.cells[bi];
                    if (ac.radius <= bc.radius * kEatRatio)
                        continue;
                    const float d = std::hypot(ac.x - bc.x, ac.y - bc.y);
                    if (d < ac.radius)
                    {
                        ac.radius = std::sqrt(ac.radius * ac.radius + bc.radius * bc.radius);
                        eaten = true;
                        break;
                    }
                }
                if (eaten)
                    b.cells.erase(b.cells.begin() + bi);
                else
                    ++bi;
            }
            if (b.cells.empty())
                dead.push_back(b.id);
        }
    }
    for (uint32_t id : dead)
    {
        auto it = players_.find(id);
        if (it == players_.end())
            continue;
        Player &p = it->second;
        p.cells.clear();
        Cell c;
        c.x = randCoord();
        c.y = randCoord();
        c.radius = kStartRadius;
        p.cells.push_back(c);
    }

    if (food_.size() < kFoodTarget)
        spawnFood(kFoodTarget - food_.size());

    return dead;
}

protocol::StateMsg Game::snapshot() const
{
    protocol::StateMsg msg;
    for (const auto &[id, p] : players_)
    {
        for (const Cell &c : p.cells)
        {
            protocol::PlayerState s;
            s.id = id;
            s.x = c.x;
            s.y = c.y;
            s.radius = c.radius;
            s.score = static_cast<uint32_t>(c.radius * c.radius);
            s.name = p.name;
            msg.players.push_back(std::move(s));
        }
    }
    msg.food = food_;
    return msg;
}

void Game::spawnFood(std::size_t count)
{
    food_.reserve(food_.size() + count);
    for (std::size_t i = 0; i < count; ++i)
    {
        protocol::FoodState f;
        f.id = nextFoodId_++;
        f.x = randCoord();
        f.y = randCoord();
        food_.push_back(f);
    }
}

float Game::randCoord() const
{
    std::uniform_real_distribution<float> dist(0.f, protocol::WORLD_SIZE);
    return dist(rng());
}
