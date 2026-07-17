#!/bin/bash
#SBATCH --output=benchmarks/logs/mpi_strong_scaling%j.log
#SBATCH --error=benchmarks/logs/mpi_strong_scaling%j.err
#SBATCH --nodes=5
#SBATCH --ntasks-per-node=24
#SBATCH --cpus-per-task=1

# Simulation parameters
GRID_X=1024
GRID_Y=1024
ITERATIONS=1000
SNAPSHOT_FREQ=999999 # IO off

# Strong-scaling parameters
MAX_NODES=5
INTRA_TASKS=(1 2 4 8 12 24)
export OMP_NUM_THREADS=1

echo "Starting MPI strong-scaling benchmark..."

# Intra-node
for TASKS in "${INTRA_TASKS[@]}"
do
    echo "Running with ${TASKS} tasks on 1 node..."
    srun -N 1 --ntasks-per-node=${TASKS} ./out/lbm $GRID_X $GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done

# Inter-node
for (( N=2; N<=MAX_NODES; N++ ))
do
    TOTAL_TASKS=$(( N * 24 ))
    echo "Running with ${TOTAL_TASKS} tasks on ${N} nodes..."
    srun -N ${N} --ntasks-per-node=24 ./out/lbm $GRID_X $GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done

echo "Done!"