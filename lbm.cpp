#include <iostream>
#include <cstdint>
#include <vector>
#include <array>
#include <fstream>
#include <algorithm>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "external/stb_image_write.h"

#include "lbm/lbm_types.hpp"
#include "lbm/lbm_constants.hpp"
#include "mpi.h"

// Functions declaration
static inline Params parseSimulationParams(int argc, char *argv[]);
static inline void initializeGrid(std::vector<Cell> &grid, 
    const float rho0, const Vec2<float> u0,
    uint32_t localGridX, uint32_t localGridY,
    uint32_t offsetX, uint32_t offsetY
);
static inline const MacroscopicState computeMacroscopicState(const Cell &cell);
static inline const std::array<float, Q> computeEquilibriumState(const MacroscopicState macro);
static inline void saveSnapshot(
    const std::vector<Cell> &grid, std::vector<Snapshot>& snapshot, uint32_t t,
    uint32_t rank,  uint32_t localGridX, uint32_t localGridY,
    uint32_t offsetX, uint32_t offsetY, uint32_t stride
);
void savePerformanceToCSV(
    const std::string& filename, 
    int numRanks, uint32_t gridX, uint32_t gridY, uint32_t iterations,
    const double* minTimes, const double* maxTimes, const double* sumTimes
);
void printProgress(uint32_t t, uint32_t total);
MPI_Datatype createMPI_CellDatatype();

Params g_params;

Params parseSimulationParams(int argc, char *argv[])
{
    if (argc < 5)
    {
        std::printf("Usage: ./lbm gridSizeX gridSizeY iterations snapshotFreq\n");
        std::exit(EXIT_FAILURE);
    }
    return {
        static_cast<uint32_t>(std::strtoul(argv[1], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)),
        static_cast<uint32_t>(std::strtoul(argv[4], nullptr, 10)),
    };
}

void initializeGrid(std::vector<Cell> &grid, 
    const float rho0, const Vec2<float> u0,
    uint32_t localGridX, uint32_t localGridY,
    uint32_t offsetX, uint32_t offsetY
)
{
    const float cx = g_params.gridX * 0.25f;
    const float cy = g_params.gridY * 0.5f;
    const float radius = g_params.gridY * 0.05f;

    // Compute initial equilibrium state
    const auto feq = computeEquilibriumState({rho0, u0});

    // Initialize grid
    int stride = localGridX + 2;

    // NOTE: 1 & local* are the halo cells indices
    #pragma omp parallel for
    for (int j = 1; j <= localGridY; j++)
    {
        for (int i = 1; i <= localGridX; i++)
        {
            int globalX = offsetX + (i - 1);
            int globalY = offsetY + (j - 1);

            float dx = globalX - cx;
            float dy = globalY - cy;

            bool wall = (dx * dx + dy * dy) < radius * radius;

            int idx = j * stride + i;

            grid[idx].f = feq;
            grid[idx].isWall = wall;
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

void saveSnapshot(
    const std::vector<Cell> &grid, std::vector<Snapshot>& snapshot, uint32_t t,
    uint32_t rank,  uint32_t localGridX, uint32_t localGridY,
    uint32_t offsetX, uint32_t offsetY, uint32_t stride
)
{
    // Fill snapshot data structure excluding halo cells
    #pragma omp parallel for
    for(uint32_t j = 1; j <= localGridY; j++)
    {
        for(uint32_t i = 1; i <= localGridX; i++)
        {
            uint32_t localIdx = (j - 1) * localGridX + (i - 1); // no halos
            uint32_t idx = j * stride + i; // with halos

            const Cell& cell = grid[idx];
            const auto macro = computeMacroscopicState(cell);
            
            snapshot[localIdx].rho = macro.rho;
            snapshot[localIdx].ux = macro.u.x;
            snapshot[localIdx].uy = macro.u.y;
            snapshot[localIdx].isWall = static_cast<uint8_t>(cell.isWall);
        }
    }

    // Fill snapshot header
    SnapshotHeader header;
    header.t = t;
    header.globalNx = g_params.gridX;
    header.globalNy = g_params.gridY;
    header.localNx = localGridX;
    header.localNy = localGridY;
    header.offsetX = offsetX;
    header.offsetY = offsetY;
    header.rank = rank;

    // Save snapshot
    std::ofstream file(
        "out/simulation_rank_" + std::to_string(rank) + ".bin",
        std::ios::binary | std::ios::app
    );
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    file.write(
        reinterpret_cast<const char*>(snapshot.data()),
        snapshot.size() * sizeof(Snapshot)
    );
}

void savePerformanceToCSV(
    const std::string& filename, 
    int numRanks, uint32_t gridX, uint32_t gridY, uint32_t iterations,
    const double* minTimes, const double* maxTimes, const double* sumTimes) 
{
    // Open output fstream in append mode
    std::ofstream csv(filename, std::ios::app);
    
    // If the file is new, write a descriptive header row first
    std::ifstream checkEmpty(filename);
    if (checkEmpty.peek() == std::ifstream::traits_type::eof()) {
        csv << "Ranks,GridX,GridY,Iterations,"
            << "Init_Min,Init_Max,Init_Avg,"
            << "Coll_Min,Coll_Max,Coll_Avg,"
            << "Halo_Min,Halo_Max,Halo_Avg,"
            << "Stream_Min,Stream_Max,Stream_Avg,"
            << "IO_Min,IO_Max,IO_Avg,"
            << "Sim_Min,Sim_Max,Sim_Avg\n";
    }
    checkEmpty.close();

    // Write out the configuration variables followed by the metrics
    csv << numRanks << "," << gridX << "," << gridY << "," << iterations << ",";
    
    // Loop through our 5 sections and log min, max, and avg
    for (int i = 0; i < Section::NUM_SECTIONS; ++i) {
        double avg = sumTimes[i] / numRanks;
        csv << minTimes[i] << "," << maxTimes[i] << "," << avg;
        if (i < Section::NUM_SECTIONS - 1) csv << ",";
    }
    csv << "\n";
    csv.close();
}

void printProgress(uint32_t t, uint32_t total)
{
    const int width = 20; // 20 blocks -> 5% per block
    float progress = float(t) / float(total);

    int filled = std::clamp(int(progress * width), 0, width);

    std::printf("\r[");
    for (int i = 0; i < width; i++)
    {
        if (i < filled)
            std::printf("█");
        else
            std::printf(" ");
    }

    std::printf("] %3d%%", int(progress * 100));

    std::fflush(stdout);
}

MPI_Datatype createMPI_CellDatatype()
{
    MPI_Datatype MPI_Cell;
    const int nBlocks = 2;
    int blockLengths[nBlocks] = {
        Q,  // f array
        1   // isWall
    };

    MPI_Datatype types[nBlocks] = {
        MPI_FLOAT,
        MPI_UINT8_T   // safer than MPI_BOOL
    };

    MPI_Aint offsets[nBlocks];
    Cell dummy;
    MPI_Aint base;

    MPI_Get_address(&dummy, &base);
    MPI_Get_address(&dummy.f, &offsets[0]);
    MPI_Get_address(&dummy.isWall, &offsets[1]);

    offsets[0] -= base;
    offsets[1] -= base;

    MPI_Type_create_struct(
        nBlocks,
        blockLengths,
        offsets,
        types,
        &MPI_Cell
    );

    MPI_Type_commit(&MPI_Cell);

    return MPI_Cell;
}

int main(int argc, char *argv[])
{
    // Parse arguments
    g_params = parseSimulationParams(argc, argv);

    // Initialize MPI
    MPI_Init(&argc, &argv);
    int size, rank;
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);

    // Create Cartesian communicator
    int dims[2] = {0, 0};
    MPI_Dims_create(size, 2, dims);
    int periods[2] = {0, 0}; // no wrap-around
    MPI_Comm comm;
    MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, 0, &comm);

    // Get current process coordinates
    int coords[2];
    MPI_Cart_coords(comm, rank, 2, coords);

    // Get neighbours coordinates
    int north, south, west, east;
    // NOTE: direction 0 - X-axis, direction 1 - Y-axis
    // (communicator, axis, shift amount, srcRank, destRank)
    MPI_Cart_shift(comm, 0, 1, &west, &east);
    MPI_Cart_shift(comm, 1, 1, &north, &south);

    // Subdivide domain
    int localGridX = g_params.gridX / dims[0];
    int localGridY = g_params.gridY / dims[1];
    int offsetX = coords[0] * localGridX;
    int offsetY = coords[1] * localGridY;
    uint32_t stride = localGridX + 2;

    // Timers allocation
    double t0, t1;
    t0 = MPI_Wtime();

    // Allocate memory for snapshot data structure (it excludes halo cells)
    std::vector<Snapshot> snapshot(localGridX * localGridY);

    // Define initial density & velocity
    // TODO: add to args
    const float rho0 = 1.0f; // TODO: should be constant throughout the simulation
    const Vec2<float> u0 = {0.0f, 0.0f};

    // Viscosity
    // TODO: nu should be passed through args (nu = 0.1 now)
    const float tau = 3.0f * 0.03f + 0.5f;
    const float omega = 1 / tau;

    // Create & initialize local grid to the equilibrium state
    // NOTE: +2 is for the halo cells
    std::vector<Cell> grid((localGridX + 2) * (localGridY + 2));
    std::vector<Cell> next((localGridX + 2) * (localGridY + 2));
    initializeGrid(grid, rho0, u0, localGridX, localGridY, offsetX, offsetY);

    // Allocate halo exchange buffers
    MPI_Datatype MPI_Cell = createMPI_CellDatatype();
    std::vector<Cell> sendNorth(localGridX + 2);
    std::vector<Cell> recvNorth(localGridX + 2);
    std::vector<Cell> sendSouth(localGridX + 2);
    std::vector<Cell> recvSouth(localGridX + 2);
    std::vector<Cell> sendWest(localGridY);
    std::vector<Cell> recvWest(localGridY);
    std::vector<Cell> sendEast(localGridY);
    std::vector<Cell> recvEast(localGridY);

    // Initialize performance variables
    std::array<double, Section::NUM_SECTIONS> tSection = {};
    t1 = MPI_Wtime();
    tSection[Section::INITIALIZATION] = (t1 - t0);

    // SIMULATIONS

    // Wait until all ranks have finished the initialization phase
    // NOTE: this should reduce noise in the duration measurement of
    // the simulation loop
    MPI_Barrier(comm);
    double simulationStart = MPI_Wtime();
    for (uint32_t t = 0; t < g_params.iterations; t++)
    {
        // COLLISION PHASE
        t0 = MPI_Wtime();
        #pragma omp parallel for schedule(dynamic, 16)
        for (uint32_t j = 1; j <= localGridY; j++)
        {
            for (uint32_t i = 1; i <= localGridX; i++)
            {
                // Retrieve current cell reference
                Cell& cell = grid[j * stride + i];
                Cell& out = next[j * stride + i];

                // Skip collision phase if cell is a wall
                if (cell.isWall)
                {
                    out = cell;
                    continue;
                }

                // Compute macroscopic state (cell overall density & velocity)
                const auto macro = computeMacroscopicState(cell);

                // Compute equilibrium state
                const auto feq = computeEquilibriumState(macro);

                // Collision
                for (uint32_t k = 0; k < Q; k++)
                {
                    out.f[k] = cell.f[k] + ((feq[k] - cell.f[k]) * omega);
                }
            }
        }
        t1 = MPI_Wtime();
        tSection[Section::COLLISION] += (t1 - t0);

        // HALO EXCHANGE
        if (size > 1)
        {
            t0 = MPI_Wtime();
            // Pack W/E
            for (uint32_t j = 1; j <= localGridY; j++)
            {
                uint32_t base = j * stride;
                sendWest[j-1] = next[base + 1];
                sendEast[j-1] = next[base + localGridX];
            }
    
            // Exchange W/E halos
            MPI_Sendrecv(
                sendWest.data(), localGridY, MPI_Cell, west, 2,
                recvEast.data(), localGridY, MPI_Cell, east, 2,
                comm, MPI_STATUS_IGNORE
            );
    
            MPI_Sendrecv(
                sendEast.data(), localGridY, MPI_Cell, east, 3,
                recvWest.data(), localGridY, MPI_Cell, west, 3,
                comm, MPI_STATUS_IGNORE
            );
    
            // Unpack W/E
            for (uint32_t j = 1; j <= localGridY; j++)
            {
                next[j * stride + 0]               = recvWest[j - 1];
                next[j * stride + (localGridX + 1)] = recvEast[j - 1];
            }
    
            // Pack N/S (with corners)
            for (uint32_t i = 0; i <= localGridX + 1; i++)
            {
                sendNorth[i] = next[1          * stride + i];
                sendSouth[i] = next[localGridY * stride + i];
            }
    
            // Exchange N/S halos
            MPI_Sendrecv(
                sendNorth.data(), localGridX + 2, MPI_Cell, north, 0,
                recvSouth.data(), localGridX + 2, MPI_Cell, south, 0,
                comm, MPI_STATUS_IGNORE
            );
            MPI_Sendrecv(
                sendSouth.data(), localGridX + 2, MPI_Cell, south, 1,
                recvNorth.data(), localGridX + 2, MPI_Cell, north, 1,
                comm, MPI_STATUS_IGNORE
            );
    
            // Unpack N/S
            for (uint32_t i = 0; i <= localGridX + 1; i++)
            {
                next[0 * stride + i] = recvNorth[i];
                next[(localGridY + 1) * stride + i] = recvSouth[i];
            }
            t1 = MPI_Wtime();
            tSection[Section::HALO] += (t1 - t0);
        }

        // STREAMING PHASE
        t0 = MPI_Wtime();
        #pragma omp parallel for
        for (int j = 1; j <= localGridY; j++)
        {
            for (int i = 1; i <= localGridX; i++)
            {
                Cell &dstCell = grid[j * stride + i];

                for (int k = 0; k < Q; k++)
                {
                    int srcI = i - (int)e[k].x;
                    int srcJ = j - (int)e[k].y;

                    int srcIdx = srcJ * stride + srcI;

                    // Walls
                    if (next[srcIdx].isWall)
                    {
                        dstCell.f[k] = next[j * stride + i].f[opposite[k]];
                        continue;
                    }

                    // Left inlet
                    if (coords[0] == 0 && srcI <= 0)
                    {
                        float rho = 1.0f;
                        Vec2<float> u = {0.2f, 0.0f};

                        float eu = e[k].x * u.x + e[k].y * u.y;
                        float u2 = u.x * u.x + u.y * u.y;
                        dstCell.f[k] = w[k] * rho * (1.0f + 3.0f * eu + 4.5f * eu * eu - 1.5f * u2);

                        continue;
                    }

                    // Right outlet
                    if (coords[0] == dims[0] - 1 && srcI >= localGridX + 1)
                    {
                        dstCell.f[k] = next[j * stride + i].f[k];
                        continue;
                    }

                    // Top/bottom walls
                    if ((coords[1] == 0 && srcJ <= 0) ||
                        (coords[1] == dims[1] - 1 && srcJ >= localGridY + 1))
                    {
                        dstCell.f[k] = next[j * stride + i].f[opposite[k]];
                        continue;
                    }

                    // Normal streaming
                    dstCell.f[k] = next[srcIdx].f[k];
                }
            }
        }
        t1 = MPI_Wtime();
        tSection[Section::STREAMING] += (t1 - t0);

        // VISUALIZATION
        if (t % g_params.snapshotFreq == 0)
        {
            t0 = MPI_Wtime();
            saveSnapshot(grid, snapshot, t, rank, localGridX, localGridY, offsetX, offsetY, stride);
            t1 = MPI_Wtime();
            tSection[Section::SNAPSHOT_IO] += (t1 - t0);
        }

        // Progress
        if (rank == 0)
            printProgress(t, g_params.iterations);
    }

    // Wait until all processes finish their last iteration
    MPI_Barrier(comm);

    // Compute total duration of the simulation (local)
    double simulationEnd = MPI_Wtime();
    tSection[Section::SIMULATION] += (simulationEnd - simulationStart);

    // Aggregate performance measurements
    double maxTimes[NUM_SECTIONS] = {0.0};
    double minTimes[NUM_SECTIONS] = {0.0};
    double sumTimes[NUM_SECTIONS] = {0.0};

    MPI_Reduce(tSection.data(), maxTimes, NUM_SECTIONS, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(tSection.data(), minTimes, NUM_SECTIONS, MPI_DOUBLE, MPI_MIN, 0, MPI_COMM_WORLD);
    MPI_Reduce(tSection.data(), sumTimes, NUM_SECTIONS, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

    if (rank == 0) 
    {
        const char* labels[NUM_SECTIONS] = {
            "Initialization", 
            "Collision", 
            "Halo Exchange", 
            "Streaming", 
            "Snapshot I/O",
            "Simulation"
        };

        std::printf("\n==================== PERFORMANCE REPORT ====================\n");
        std::printf("%-16s | %-12s | %-12s | %-12s\n", "Section Name", "Min (s)", "Max (s)", "Avg (s)");
        std::printf("------------------------------------------------------------\n");
        
        for (int i = 0; i < NUM_SECTIONS; ++i) 
        {
            // Calculate the true average by dividing the sum by total MPI processes (size)
            double avgTime = sumTimes[i] / size;
            std::printf("%-16s | %12.5f | %12.5f | %12.5f\n", labels[i], minTimes[i], maxTimes[i], avgTime);
        }
        std::printf("============================================================\n");

        // Save to CSV for later visualization
        savePerformanceToCSV("performance_data.csv", size, g_params.gridX, g_params.gridY, g_params.iterations, minTimes, maxTimes, sumTimes);
    }

    // Terminate MPI
    MPI_Finalize();
}
