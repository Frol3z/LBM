#pragma once

#include <array>
#include <cstdint>
#include "lbm/vec2.hpp"

constexpr uint32_t Q = 9;

struct Params
{
    uint32_t gridX;
    uint32_t gridY;
    uint32_t iterations;
    uint32_t snapshotFreq;
    uint32_t logFreq;
};

struct Cell
{
    std::array<float, Q> f;
    bool isWall;
};

struct MacroscopicState
{
    float rho;     // density
    Vec2<float> u; // velocity
};