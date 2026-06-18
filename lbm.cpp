#include <iostream>
#include <cstdint>
#include <vector>
#include <array>
#include <filesystem>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

constexpr uint32_t Q = 9;

template <typename T>
struct Vec2
{
    T x;
    T y;

    // Vector scaling: Vec2<t> * scalar
    template <typename S>
    Vec2 operator*(S scalar) const
    {
        return {
            static_cast<T>(x * scalar),
            static_cast<T>(y * scalar)};
    }

    Vec2 &operator+=(const Vec2 &other)
    {
        x += other.x;
        y += other.y;
        return *this;
    }

    template <typename S>
    Vec2 &operator/=(S scalar)
    {
        x /= scalar;
        y /= scalar;
        return *this;
    }
};

// float * Vec2<T>
template <typename S, typename T>
Vec2<T> operator*(S scalar, const Vec2<T> &v)
{
    return v * scalar;
}

typedef struct Params
{
    uint32_t gridX;
    uint32_t gridY;
    uint32_t iterations;
    uint32_t snapshotFreq;
    uint32_t logFreq;
} Params;

typedef struct Cell
{
    std::array<float, Q> f;
    bool isWall;
} Cell;

typedef struct MacroscopicState
{
    float rho;     // density
    Vec2<float> u; // velocity
} MacroscopicState;

// Functions declaration
static inline Params parseSimulationParams(int argc, char *argv[]);
static inline void initializeGrid(std::vector<Cell> &grid,
    const float rho, const Vec2<float> u,
    const std::array<Vec2<float>, Q> &e,
    const std::array<float, Q> &w
);
static inline const MacroscopicState computeMacroscopicState(const Cell &cell, const std::array<Vec2<float>, Q>& e);
static inline const std::array<float, Q> computeEquilibriumState(
    const MacroscopicState macro,
    const std::array<Vec2<float>, Q> &e,
    const std::array<float, Q> &w
);
static inline void saveSnapshot(
    const std::vector<Cell> &grid,
    const std::array<Vec2<float>, Q> &e,
    uint32_t t
);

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

void initializeGrid(
    std::vector<Cell> &grid,
    const float rho,
    const Vec2<float> u,
    const std::array<Vec2<float>, Q> &e,
    const std::array<float, Q> &w)
{
    const float cx = g_params.gridX * 0.25f;
    const float cy = g_params.gridY * 0.5f;
    const float radius = g_params.gridY * 0.05f;

    // Compute initial equilibrium state
    const auto feq = computeEquilibriumState({rho, u}, e, w);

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

const MacroscopicState computeMacroscopicState(const Cell &cell, const std::array<Vec2<float>, Q>& e)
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

const std::array<float, Q> computeEquilibriumState(
    const MacroscopicState macro,
    const std::array<Vec2<float>, Q> &e,
    const std::array<float, Q> &w)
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

void saveSnapshot(
    const std::vector<Cell> &grid,
    const std::array<Vec2<float>, Q> &e,
    uint32_t t,
    std::vector<Vec2<float>>& velocityField,
    std::vector<uint8_t>& snapshot)
{
    // Compute velocity field
    for (uint32_t i = 0; i < g_params.gridX; i++)
    {
        for (uint32_t j = 0; j < g_params.gridY; j++)
        {
            const Cell &cell = grid[j * g_params.gridX + i];
            const auto macro = computeMacroscopicState(cell, e);
            velocityField[j * g_params.gridX + i] = macro.u;
        }
    }

    // Compute vorticity
    const float vortScale = 0.05f; // tune experimentally
    for (uint32_t i = 1; i < g_params.gridX - 1; i++)
    {
        for (uint32_t j = 1; j < g_params.gridY - 1; j++)
        {

            int idx = (j * g_params.gridX + i) * 3;

            if (grid[j * g_params.gridX + i].isWall)
            {
                snapshot[idx + 0] = 255;
                snapshot[idx + 1] = 255;
                snapshot[idx + 2] = 255;
                continue;
            }

            float duy_dx =
                (velocityField[j * g_params.gridX + (i + 1)].y -
                 velocityField[j * g_params.gridX + (i - 1)].y) *
                0.5f;

            float dux_dy =
                (velocityField[(j + 1) * g_params.gridX + i].x -
                 velocityField[(j - 1) * g_params.gridX + i].x) *
                0.5f;

            float vort = duy_dx - dux_dy;

            // normalize to [-1,1]
            float t = vort / vortScale;
            t = std::max(-1.0f, std::min(t, 1.0f));

            uint8_t r, g, b;

            if (t > 0)
            {
                // white -> red
                r = 255;
                g = (uint8_t)(255 * (1 - t));
                b = (uint8_t)(255 * (1 - t));
            }
            else
            {
                // blue -> white
                float s = -t;
                r = (uint8_t)(255 * (1 - s));
                g = (uint8_t)(255 * (1 - s));
                b = 255;
            }

            snapshot[idx + 0] = r;
            snapshot[idx + 1] = g;
            snapshot[idx + 2] = b;
        }
    }

    // Save simulation snapshot
    std::string filename = "tmp/" + std::to_string(t) + ".png";
    stbi_write_png(
        filename.c_str(),
        static_cast<int>(g_params.gridX), static_cast<int>(g_params.gridY),
        3, snapshot.data(), g_params.gridX * 3);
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
    float rho = 1.0f;
    Vec2<float> u = {0.2f, 0.0f};

    // Define additional parameters
    // Velocity directions
    // NOTE: coordinate system is X-right, Y-up
    const std::array<Vec2<float>, Q> e = {{
        {0, 0},   // e0 (rest)
        {1, 0},   // e1 (right)
        {0, 1},   // e2 (up)
        {-1, 0},  // e3 (left)
        {0, -1},  // e4 (down)
        {1, 1},   // e5 (up-right)
        {-1, 1},  // e6 (up-left)
        {-1, -1}, // e7 (down-left)
        {1, -1}   // e8 (down-right)
    }};

    // Opposite directions
    const std::array<uint32_t, Q> opposite = {
        0, 3, 4, 1, 2, 7, 8, 5, 6};

    // Directions weights
    const std::array<float, Q> w = {
        4.0f / 9.0f,  // w0 (rest)
        1.0f / 9.0f,  // w1 (right)
        1.0f / 9.0f,  // w2 (up)
        1.0f / 9.0f,  // w3 (left)
        1.0f / 9.0f,  // w4 (down)
        1.0f / 36.0f, // w5 (up-right)
        1.0f / 36.0f, // w6 (up-left)
        1.0f / 36.0f, // w7 (down-left)
        1.0f / 36.0f, // w8 (down-right)
    };

    // Viscosity
    // TODO: nu should be passed through args (nu = 0.1 now)
    const float tau = 3.0f * 0.03f + 0.5f;
    const float omega = 1 / tau;

    // Create & initialize grid to the equilibrium state
    std::vector<Cell> grid(g_params.gridX * g_params.gridY);
    std::vector<Cell> next(g_params.gridX * g_params.gridY);
    initializeGrid(grid, rho, u, e, w);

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
                const auto macro = computeMacroscopicState(cell, e);

                // Compute equilibrium state
                const auto feq = computeEquilibriumState(macro, e, w);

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
            saveSnapshot(next, e, t, velocityField, snapshot);

        // Swap grids
        std::swap(grid, next);

        // Progress
        if (t % g_params.logFreq == 0)
            std::printf("Progress: %d/%d\n", t, g_params.iterations);
    }
}
