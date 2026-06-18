#include <iostream>
#include <cstdint>
#include <vector>
#include <array>
#include <filesystem>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "external/stb_image_write.h"

#include "lbm/lbm_types.hpp"
#include "lbm/lbm_constants.hpp"

// Functions declaration
static inline Params parseSimulationParams(int argc, char *argv[]);
static inline void initializeGrid(std::vector<Cell> &grid, const float rho, const Vec2<float> u);
static inline const MacroscopicState computeMacroscopicState(const Cell &cell);
static inline const std::array<float, Q> computeEquilibriumState(const MacroscopicState macro);
static inline void saveSnapshot(const std::vector<Cell> &grid, uint32_t t, std::vector<Vec2<float>>& velocityField, std::vector<uint8_t>& snapshot);

Params g_params;

Params parseSimulationParams(int argc, char *argv[])
{
    if (argc < 6)
    {
        std::printf("Usage: ./lbm gridSizeX gridSizeY iterations snapshotFreq logFreq\n");
        std::exit(EXIT_FAILURE);
    }
    return {
        static_cast<uint32_t>(std::strtoul(argv[1], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[4], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[5], nullptr, 10)),
    };
}

// TODO: clarify the role, and rename rho to rho0 & u to u0
void initializeGrid(std::vector<Cell> &grid, const float rho, const Vec2<float> u)
{
    const float cx = g_params.gridX * 0.25f;
    const float cy = g_params.gridY * 0.5f;
    const float radius = g_params.gridY * 0.05f;

    // Compute initial equilibrium state
    const auto feq = computeEquilibriumState({rho, u});

    // Initialize grid
    for (uint32_t i = 0; i < g_params.gridX; i++)
    {
        for (uint32_t j = 0; j < g_params.gridY; j++)
        {
            float dx = i - cx;
            float dy = j - cy;
            bool wall = (dx * dx + dy * dy) < radius * radius;
            grid[j * g_params.gridX + i] = {feq, wall};
        }
    }
}

const MacroscopicState computeMacroscopicState(const Cell &cell)
{
    // Compute rho and u
    float rho = 0.0f;
    Vec2<float> u = {0.0f, 0.0f};
    for (uint32_t k = 0; k < Q; k++)
    {
        rho += cell.f[k];
        u += cell.f[k] * e[k];
    }
    u /= rho;
    return { rho, u };
}

const std::array<float, Q> computeEquilibriumState(const MacroscopicState macro)
{
    std::array<float, Q> feq;
    float rho = macro.rho;
    Vec2<float> u = macro.u;

    const float u2 = u.x * u.x + u.y * u.y;
    for (uint32_t k = 0; k < Q; k++)
    {
        float eu = e[k].x * u.x + e[k].y * u.y;
        feq[k] = w[k] * rho * (1.0f + 3.0f * eu + 4.5f * eu * eu - 1.5f * u2);
    }
    return feq;
}

void saveSnapshot(const std::vector<Cell> &grid,
                  uint32_t t,
                  std::vector<Vec2<float>> &velocityField,
                  std::vector<uint8_t> &snapshot)
{
    const int X = g_params.gridX;
    const int Y = g_params.gridY;

    // Compute velocity field
    for (int j = 0; j < Y; j++)
    {
        for (int i = 0; i < X; i++)
        {
            const Cell &cell = grid[j * X + i];
            const auto macro = computeMacroscopicState(cell);
            velocityField[j * X + i] = macro.u;
        }
    }

    // Compute vorticity
    auto at = [&](int x, int y) -> const Vec2<float> &
    {
        x = std::max(0, std::min(x, X - 1));
        y = std::max(0, std::min(y, Y - 1));
        return velocityField[y * X + x];
    };

    std::vector<float> vortField(X * Y);
    float maxAbsVort = 1e-6f;

    for (int j = 0; j < Y; j++)
    {
        for (int i = 0; i < X; i++)
        {
            if (grid[j * X + i].isWall)
            {
                vortField[j * X + i] = 0.0f;
                continue;
            }

            float duy_dx = (at(i + 1, j).y - at(i - 1, j).y) * 0.5f;
            float dux_dy = (at(i, j + 1).x - at(i, j - 1).x) * 0.5f;

            float vort = duy_dx - dux_dy;

            vortField[j * X + i] = vort;
            maxAbsVort = std::max(maxAbsVort, std::abs(vort));
        }
    }

    const float invScale = 1.0f / maxAbsVort;

    // Color mapping
    for (int j = 0; j < Y; j++)
    {
        for (int i = 0; i < X; i++)
        {
            int idx = (j * X + i) * 3;

            if (grid[j * X + i].isWall)
            {
                snapshot[idx + 0] = 30;
                snapshot[idx + 1] = 30;
                snapshot[idx + 2] = 30;
                continue;
            }

            float t = vortField[j * X + i] * invScale;
            t = std::max(-1.0f, std::min(1.0f, t));

            uint8_t r, g, b;

            if (t > 0.0f)
            {
                r = 255;
                g = (uint8_t)(255 * (1.0f - t));
                b = (uint8_t)(255 * (1.0f - t));
            }
            else
            {
                float s = -t;
                r = (uint8_t)(255 * (1.0f - s));
                g = (uint8_t)(255 * (1.0f - s));
                b = 255;
            }

            snapshot[idx + 0] = r;
            snapshot[idx + 1] = g;
            snapshot[idx + 2] = b;
        }
    }

    // Save image
    std::string filename = "tmp/" + std::to_string(t) + ".png";
    stbi_write_png(filename.c_str(), X, Y, 3, snapshot.data(), X * 3);
}

int main(int argc, char *argv[])
{
    // Parse arguments
    g_params = parseSimulationParams(argc, argv);

    // Create folder for temporary files
    std::filesystem::create_directories("tmp");

    // Allocate memory for visualization data structures
    std::vector<Vec2<float>> velocityField(g_params.gridX * g_params.gridY);
    std::vector<uint8_t> snapshot(g_params.gridX * g_params.gridY * 3);

    // Define initial density & velocity
    // TODO: add to args
    const float rho0 = 1.0f; // TODO: should be constant throughout the simulation
    const Vec2<float> u0 = {0.0f, 0.0f};

    // Viscosity
    // TODO: nu should be passed through args (nu = 0.1 now)
    const float tau = 3.0f * 0.03f + 0.5f;
    const float omega = 1 / tau;

    // Create & initialize grid to the equilibrium state
    std::vector<Cell> grid(g_params.gridX * g_params.gridY);
    std::vector<Cell> next(g_params.gridX * g_params.gridY);
    initializeGrid(grid, rho0, u0);

    // SIMULATIONS
    for (uint32_t t = 0; t < g_params.iterations; t++)
    {

        // Clean-up next grid
        for (size_t i = 0; i < next.size(); i++)
        {
            next[i].f.fill(0.0f);
            next[i].isWall = grid[i].isWall;
        }

        // COLLISION PHASE
        for (uint32_t i = 0; i < g_params.gridX; i++)
        {
            for (uint32_t j = 0; j < g_params.gridY; j++)
            {
                // Retrieve current cell reference
                Cell &cell = grid[j * g_params.gridX + i];

                // Skip collision phase if cell is a wall
                if (cell.isWall)
                    continue;

                // Compute macroscopic state (cell overall density & velocity)
                const auto macro = computeMacroscopicState(cell);

                // Compute equilibrium state
                const auto feq = computeEquilibriumState(macro);

                // Collision
                for (uint32_t k = 0; k < Q; k++)
                {
                    cell.f[k] = cell.f[k] + ((feq[k] - cell.f[k]) * omega);
                }
            }
        }

        // STREAMING PHASE
        for (uint32_t i = 0; i < g_params.gridX; i++)
        {
            for (uint32_t j = 0; j < g_params.gridY; j++)
            {
                // Retrieve current cell reference
                Cell &dstCell = next[j * g_params.gridX + i];

                for (uint32_t k = 0; k < Q; k++)
                {
                    // Compute neighbour cell indices for direction k
                    // from which fluid will be pulled from
                    int srcI = i - (int)e[k].x;
                    int srcJ = j - (int)e[k].y;

                    // SIMULATION RULES
                    // Left inlet
                    if (srcI < 0)
                    {
                        // Compute equilibrium state for direction k & update cell
                        float rho = 1.0f;
                        Vec2<float> u = {0.2f, 0.0f};
                        float u2 = u.x * u.x + u.y * u.y;
                        float eu = e[k].x * u.x + e[k].y * u.y;
                        dstCell.f[k] = w[k] * rho * (1.0f + 3.0f * eu + 4.5f * eu * eu - 1.5f * u2);
                        continue;
                    }

                    // Right outlet
                    if (srcI >= (int)g_params.gridX)
                    {
                        dstCell.f[k] = grid[j * g_params.gridX + (g_params.gridX - 1)].f[k];
                        continue;
                    }

                    // Top/bottom
                    if (srcJ < 0 || srcJ >= (int)g_params.gridY)
                    {
                        dstCell.f[k] = grid[j * g_params.gridX + i].f[opposite[k]];
                        continue;
                    }

                    // Wall
                    if (grid[srcJ * g_params.gridX + srcI].isWall)
                    {
                        const Cell &srcCell = grid[j * g_params.gridX + i];
                        dstCell.f[k] = srcCell.f[opposite[k]];
                        continue;
                    }

                    // Normal streaming
                    dstCell.f[k] = grid[srcJ * g_params.gridX + srcI].f[k];
                }
            }
        }

        // VISUALIZATION
        if (t % g_params.snapshotFreq == 0)
            saveSnapshot(next, t, velocityField, snapshot);

        // Swap grids
        std::swap(grid, next);

        // Progress
        if (t % g_params.logFreq == 0)
            std::printf("Progress: %d/%d\n", t, g_params.iterations);
    }
}
