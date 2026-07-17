#!/bin/bash
#SBATCH --output=benchmarks/logs/omp_strong_scaling%j.log
#SBATCH --error=benchmarks/logs/omp_strong_scaling%j.err
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=24

# Configuration
GRID_X=1024
GRID_Y=1024
ITERATIONS=1000
SNAPSHOT_FREQ=999999 # I/O off

echo "Starting OpenMP strong scaling benchmark..."
echo "Configuration: Grid=${GRID_X}x${GRID_Y}, Iterations=${ITERATIONS}"

# Scaliamo i thread sfruttando i core allocati
for THREADS in 1 2 4 8 12 16 20 24
do
    echo "Running with ${THREADS} OpenMP threads..."
    export OMP_NUM_THREADS=${THREADS}
    srun --cpus-per-task=${THREADS} ./out/lbm $GRID_X $GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done

echo "Done!"