#!/bin/bash
#SBATCH --output=benchmarks/logs/hybrid_grid%j.log
#SBATCH --error=benchmarks/logs/hybrid_grid%j.err
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=24

# Configuration
GRID_X=2048
GRID_Y=2048
ITERATIONS=1000
SNAPSHOT_FREQ=999999 # I/O off

echo "Starting MPI+OpenMP grid test on 1 node..."
echo "Configuration: Grid=${GRID_X}x${GRID_Y}, Iterations=${ITERATIONS}"

# Configuration matrix (MPI ranks - OpenMP threads)
CONFIGS=(
    "24 1"
    "12 2"
    "6 4"
    "2 12"
    "1 24"
)

for CONFIG in "${CONFIGS[@]}"
do
    # Parsing of the values
    set -- $CONFIG
    RANKS=$1
    THREADS=$2

    echo "Configuration: ${RANKS} MPI Ranks and ${THREADS} OpenMP threads"

    # OpenMP environment
    export OMP_NUM_THREADS=${THREADS}
    export OMP_PLACES=cores
    export OMP_PROC_BIND=close

    srun --ntasks=${RANKS} \
         --cpus-per-task=${THREADS} \
         --cpu-bind=cores \
         ./out/lbm $GRID_X $GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done

echo "Done."