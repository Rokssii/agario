#pragma once

#include "protocol.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct Player
{
    uint32_t id = 0;
    std::string name;
    float x = 0.f;
    float y = 0.f;
    float radius = 20.f;
    float targetX = 0.f;
    float targetY = 0.f;
    bool hasTarget = false;
};

class Game
{
public:
    uint32_t join(std::string name);
    void leave(uint32_t id);
    void setTarget(uint32_t id, float x, float y);

    // Возвращает id игроков, которых съели за этот тик.
    std::vector<uint32_t> tick(float dt);

    protocol::StateMsg snapshot() const;

private:
    void spawnFood(std::size_t count);
    float randCoord() const;

    uint32_t nextPlayerId_ = 1;
    uint32_t nextFoodId_ = 1;
    std::unordered_map<uint32_t, Player> players_;
    std::vector<protocol::FoodState> food_;
};
