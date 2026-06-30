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

struct SnapshotHeader
{
    uint32_t t;             // Iteration
    uint32_t globalNx;      // Global grid size
    uint32_t globalNy;
    uint32_t localNx;       // Local grid size
    uint32_t localNy;
    uint32_t offsetX;
    uint32_t offsetY;
    uint32_t rank;
};

// Enforce compact alignment
#pragma pack(push, 1)
struct Snapshot
{
    float rho;
    float ux;
    float uy;
    uint8_t isWall;
};
#pragma pack(pop)

enum class Tag {
    North = 0,
    South = 1,
    West = 2,
    East = 3
};