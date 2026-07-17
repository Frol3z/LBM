#!/bin/bash
#SBATCH --output=benchmarks/logs/mpi_weak_scaling%j.log
#SBATCH --error=benchmarks/logs/mpi_weak_scaling%j.err
#SBATCH --nodes=5
#SBATCH --ntasks-per-node=24
#SBATCH --cpus-per-task=1

# Configuration
ITERATIONS=1000
SNAPSHOT_FREQ=999999 # I/O off

echo "Starting MPI weak scaling benchmark (1024x1024 cells per rank)..."
export OMP_NUM_THREADS=1

# Intra-node
echo "Running with 1 task (1x1 topology) - Grid: 1024x1024"
srun -N 1 --ntasks-per-node=1 ./out/lbm 1024 1024 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 2 tasks (1x2 topology) - Grid: 1024x2048"
srun -N 1 --ntasks-per-node=2 ./out/lbm 1024 2048 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 4 tasks (2x2 topology) - Grid: 2048x2048"
srun -N 1 --ntasks-per-node=4 ./out/lbm 2048 2048 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 8 tasks (2x4 topology) - Grid: 2048x4096"
srun -N 1 --ntasks-per-node=8 ./out/lbm 2048 4096 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 12 tasks (3x4 topology) - Grid: 3072x4096"
srun -N 1 --ntasks-per-node=12 ./out/lbm 3072 4096 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 24 tasks (4x6 topology) - Grid: 4096x6144"
srun -N 1 --ntasks-per-node=24 ./out/lbm 4096 6144 $ITERATIONS $SNAPSHOT_FREQ

# Inter-node
echo "Running with 48 tasks (6x8 topology) - Grid: 6144x8192"
srun -N 2 --ntasks-per-node=24 ./out/lbm 6144 8192 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 72 tasks (6x12 topology) - Grid: 6144x12288"
srun -N 3 --ntasks-per-node=24 ./out/lbm 6144 12288 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 96 tasks (8x12 topology) - Grid: 8192x12288"
srun -N 4 --ntasks-per-node=24 ./out/lbm 8192 12288 $ITERATIONS $SNAPSHOT_FREQ

echo "Running with 120 tasks (10x12 topology) - Grid: 10240x12288"
srun -N 5 --ntasks-per-node=24 ./out/lbm 10240 12288 $ITERATIONS $SNAPSHOT_FREQ

echo "Done!"