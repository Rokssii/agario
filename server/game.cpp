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

std::mt19937 &rng()
{
    static std::mt19937 gen{std::random_device{}()};
    return gen;
}
}

uint32_t Game::join(std::string name)
{
    if (name.empty())
        name = "Player";
    if (name.size() > protocol::MAX_NAME_LEN)
        name.resize(protocol::MAX_NAME_LEN);

    Player p;
    p.id = nextPlayerId_++;
    p.name = std::move(name);
    p.x = randCoord();
    p.y = randCoord();
    p.radius = kStartRadius;
    p.targetX = p.x;
    p.targetY = p.y;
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
    const float max = protocol::WORLD_SIZE;
    it->second.targetX = std::clamp(x, 0.f, max);
    it->second.targetY = std::clamp(y, 0.f, max);
    it->second.hasTarget = true;
}

std::vector<uint32_t> Game::tick(float dt)
{
    std::vector<uint32_t> dead;

    for (auto &[id, p] : players_)
    {
        if (!p.hasTarget)
            continue;
        const float dx = p.targetX - p.x;
        const float dy = p.targetY - p.y;
        const float dist = std::hypot(dx, dy);
        if (dist < 1.f)
            continue;
        const float speed = kBaseSpeed * (kStartRadius / p.radius);
        const float step = std::min(dist, speed * dt);
        p.x += dx / dist * step;
        p.y += dy / dist * step;
        p.x = std::clamp(p.x, p.radius, protocol::WORLD_SIZE - p.radius);
        p.y = std::clamp(p.y, p.radius, protocol::WORLD_SIZE - p.radius);
    }

    for (auto pit = players_.begin(); pit != players_.end(); ++pit)
    {
        Player &p = pit->second;
        for (auto fit = food_.begin(); fit != food_.end();)
        {
            const float d = std::hypot(p.x - fit->x, p.y - fit->y);
            if (d < p.radius)
            {
                p.radius = std::sqrt(p.radius * p.radius + kFoodRadius * kFoodRadius);
                fit = food_.erase(fit);
            }
            else
            {
                ++fit;
            }
        }
    }

    std::vector<uint32_t> ids;
    ids.reserve(players_.size());
    for (const auto &[id, _] : players_)
        ids.push_back(id);

    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        auto aIt = players_.find(ids[i]);
        if (aIt == players_.end())
            continue;
        for (std::size_t j = 0; j < ids.size(); ++j)
        {
            if (i == j)
                continue;
            auto bIt = players_.find(ids[j]);
            if (bIt == players_.end())
                continue;
            Player &a = aIt->second;
            Player &b = bIt->second;
            if (a.radius <= b.radius * kEatRatio)
                continue;
            const float d = std::hypot(a.x - b.x, a.y - b.y);
            if (d >= a.radius)
                continue;
            a.radius = std::sqrt(a.radius * a.radius + b.radius * b.radius);
            dead.push_back(b.id);
            players_.erase(bIt);
        }
    }

    if (food_.size() < kFoodTarget)
        spawnFood(kFoodTarget - food_.size());

    return dead;
}

protocol::StateMsg Game::snapshot() const
{
    protocol::StateMsg msg;
    msg.players.reserve(players_.size());
    for (const auto &[id, p] : players_)
    {
        protocol::PlayerState s;
        s.id = id;
        s.x = p.x;
        s.y = p.y;
        s.radius = p.radius;
        s.name = p.name;
        msg.players.push_back(std::move(s));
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
