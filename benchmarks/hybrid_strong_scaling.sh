#!/bin/bash
#SBATCH --output=benchmarks/logs/hybrid_strong_scaling%j.log
#SBATCH --error=benchmarks/logs/hybrid_strong_scaling%j.err
#SBATCH --nodes=5
#SBATCH --ntasks-per-node=4
#SBATCH --cpus-per-task=6

# Configuration (RANKS * THREADS = 24)
RANKS_PER_NODE=4
THREADS_PER_RANK=6

GRID_X=1024
GRID_Y=1024
ITERATIONS=1000
SNAPSHOT_FREQ=999999 

# OpenMP environment
export OMP_NUM_THREADS=$THREADS_PER_RANK
export OMP_PLACES=cores
export OMP_PROC_BIND=close

NODES_COUNTS=(1 2 3 4 5)

for N_NODES in "${NODES_COUNTS[@]}"
do
    echo "Running on ${N_NODES} nodes"

    TOTAL_TASKS=$((N_NODES * RANKS_PER_NODE))

    srun -N ${N_NODES} \
         -n ${TOTAL_TASKS} \
         --ntasks-per-node=${RANKS_PER_NODE} \
         --cpu-bind=cores \
         ./out/lbm $GRID_X $GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done