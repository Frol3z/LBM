#!/bin/bash
#SBATCH --output=benchmarks/logs/omp_weak_scaling%j.log
#SBATCH --error=benchmarks/logs/omp_weak_scaling%j.err
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=1
#SBATCH --cpus-per-task=24

# Configuration
ITERATIONS=1000
SNAPSHOT_FREQ=999999 # I/O off

echo "Starting OpenMP weak scaling benchmark..."

for THREADS in 1 2 4 8 12 16 20 24
do
    case $THREADS in
        1)  CURRENT_GRID_X=1024; CURRENT_GRID_Y=1024 ;;
        2)  CURRENT_GRID_X=1448; CURRENT_GRID_Y=1448 ;;
        4)  CURRENT_GRID_X=2048; CURRENT_GRID_Y=2048 ;;
        8)  CURRENT_GRID_X=2896; CURRENT_GRID_Y=2896 ;;
        12) CURRENT_GRID_X=3547; CURRENT_GRID_Y=3547 ;;
        16) CURRENT_GRID_X=4096; CURRENT_GRID_Y=4096 ;;
        20) CURRENT_GRID_X=4580; CURRENT_GRID_Y=4580 ;;
        24) CURRENT_GRID_X=5016; CURRENT_GRID_Y=5016 ;;
    esac

    echo "Running with ${THREADS} OpenMP threads..."
    echo "Current configuration: Grid=${CURRENT_GRID_X}x${CURRENT_GRID_Y}"
    
    export OMP_NUM_THREADS=${THREADS}
    srun ./out/lbm $CURRENT_GRID_X $CURRENT_GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done

echo "Done!"