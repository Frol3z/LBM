#!/bin/bash
#SBATCH --output=benchmarks/logs/hybrid_weak_scaling%j.log
#SBATCH --error=benchmarks/logs/hybrid_weak_scaling%j.err
#SBATCH --nodes=6
#SBATCH --ntasks-per-node=2
#SBATCH --cpus-per-task=12

RANKS_PER_NODE=2
THREADS_PER_RANK=12

ITERATIONS=1000
SNAPSHOT_FREQ=999999 

export OMP_NUM_THREADS=$THREADS_PER_RANK
export OMP_PLACES=cores
export OMP_PROC_BIND=close

NODES_COUNTS=(1 2 4 6)

for N_NODES in "${NODES_COUNTS[@]}"
do
    if [ $N_NODES -eq 1 ]; then CURRENT_GRID_X=1024; CURRENT_GRID_Y=2048;
    elif [ $N_NODES -eq 2 ]; then CURRENT_GRID_X=2048; CURRENT_GRID_Y=2048;
    elif [ $N_NODES -eq 4 ]; then CURRENT_GRID_X=2048; CURRENT_GRID_Y=4096;
    elif [ $N_NODES -eq 6 ]; then CURRENT_GRID_X=2048; CURRENT_GRID_Y=6144;
    fi

    TOTAL_TASKS=$((N_NODES * RANKS_PER_NODE))

    echo "Running weak scaling on ${N_NODES} nodes. Configuration: ${CURRENT_GRID_X}x${CURRENT_GRID_Y} (${TOTAL_TASKS} MPI ranks)"

    srun -N ${N_NODES} \
         -n ${TOTAL_TASKS} \
         --ntasks-per-node=${RANKS_PER_NODE} \
         --cpu-bind=cores \
         ./out/lbm $CURRENT_GRID_X $CURRENT_GRID_Y $ITERATIONS $SNAPSHOT_FREQ
done