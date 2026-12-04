#pragma once

#include "protocol.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct Cell
{
    float x = 0.f;
    float y = 0.f;
    float radius = 20.f;
    float vx = 0.f;      // импульс после сплита
    float vy = 0.f;
    float mergeCd = 0.f; // секунд до слияния с соседней клеткой
};

struct Player
{
    uint32_t id = 0;
    std::string name;
    std::vector<Cell> cells;
    float dirX = 0.f;
    float dirY = 0.f;
    bool hasTarget = false;
};

class Game
{
public:
    // forcedId != 0 — респавн под тем же id (клиент прислал JOIN повторно)
    uint32_t join(std::string name, uint32_t forcedId = 0);
    void leave(uint32_t id);
    void setTarget(uint32_t id, float x, float y);
    void split(uint32_t id);

    // озвращает id игроков, которых съели за этот тик.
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
