# Paths
VENV = .venv
PYTHON = $(VENV)/bin/python
PIP = $(VENV)/bin/pip
INCLUDE_FOLDER = include
OUT_FOLDER = out

# Executable args
GRID_SIZE_X = 512
GRID_SIZE_Y = 256
ITERATIONS = 10000
SNAPSHOT_FREQUENCY = 30
NODES = 5

# Create Python virtual environment
venv:
	@echo "Setting up Python virtual environment..."
	python3 -m venv $(VENV)
	$(PIP) install --upgrade pip
	@echo "Done!"

# Install Python dependencies
install: venv
	@echo "Installing Python dependencies..."
	$(PIP) install -r requirements.txt
	@echo "Done!"

# C++ code compilation
lbm: lbm.cpp
	@mkdir -p $(OUT_FOLDER)
	mpic++ -fopenmp lbm.cpp -I$(INCLUDE_FOLDER) -o $(OUT_FOLDER)/lbm

# Post-process
pp:
	$(PYTHON) post_process.py \
		--pattern "$(OUT_FOLDER)/simulation_rank_*.bin" \
		--mode vorticity \
		--out simulation.mp4 \
		--iterations $(ITERATIONS)

# Run the simulation & visualize result
run: install lbm
	@rm -rf $(OUT_FOLDER)/simulation_rank_*.bin
	OMP_NUM_THREADS=12
	srun --cpus-per-task=12 --ntasks-per-node=2 -N$(NODES) ./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY)
	make pp

# Clean up
clean:
	@rm performance_data.csv
	@rm -rf $(OUT_FOLDER)

# MPI strong scaling benchmark
mpi_strong_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/mpi_strong_scaling.sh

# MPI weak scaling benchmark
mpi_weak_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/mpi_weak_scaling.sh

# OpenMP strong scaling benchmark
omp_strong_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/omp_strong_scaling.sh

# OpenMP weak scaling benchmark
omp_weak_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/omp_weak_scaling.sh

# Hybrid grid benchmark
hybrid_grid: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/hybrid_grid.sh

# Hybrid strong-scaling benchmark
hybrid_strong_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/hybrid_strong_scaling.sh

# Hybrid weak-scaling benchmark
hybrid_weak_scaling: install lbm
	@rm -f performance_data.csv
	sbatch benchmarks/hybrid_weak_scaling.sh