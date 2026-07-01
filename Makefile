# Paths
VENV = .venv
PYTHON = $(VENV)/bin/python
PIP = $(VENV)/bin/pip
INCLUDE_FOLDER = include
OUT_FOLDER = out

# Executable args
GRID_SIZE_X = 256
GRID_SIZE_Y = 128
ITERATIONS = 1000
SNAPSHOT_FREQUENCY = 10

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
		--fps 60

# Run the simulation & visualize result
run: install lbm
	@rm -rf $(OUT_FOLDER)/simulation_rank_*.bin
	OMP_NUM_THREADS=6
	# Elaborate further on cpu-per-task
	srun --cpus-per-task=6 -N 1 --ntasks-per-node=4 ./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY)
	make pp

# Clean up
clean:
	@rm lbm_perf_data.csv
	@rm -rf $(OUT_FOLDER)

# BENCHMARKS
# Profiling without OpenMP
profiling_benchmark: install lbm
	@echo "Starting MPI scaling benchmark series..."
	@rm -rf $(OUT_FOLDER)/simulation_rank_*.bin
	@rm -f lbm_perf_data.csv
	@for procs in 1 2 4 8 16 ; do \
		echo "----------------------------------------------------"; \
		echo "Running with 1 Node and $$procs Processes..."; \
		echo "----------------------------------------------------"; \
		srun -N 1 --ntasks-per-node=$$procs ./$(OUT_FOLDER)/lbm \
			$(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) 999999; \
	done
	@echo "Benchmark series complete. Data accumulated in lbm_perf_data.csv"

# Profiling with OpenMP (1 MPI task)
omp_scaling_benchmark: install lbm
	@echo "Starting Pure OpenMP scaling benchmark series..."
	@rm -rf $(OUT_FOLDER)/simulation_rank_*.bin
	@rm -f lbm_perf_data.csv
	# Set snapshot frequency to a massive number to kill I/O bottlenecks during testing!
	@for threads in 1 2 4 8 12 16 24 ; do \
		echo "----------------------------------------------------"; \
		echo "Running with 1 MPI Task and $$threads OpenMP Threads..."; \
		echo "----------------------------------------------------"; \
		OMP_NUM_THREADS=$$threads srun -N 1 --ntasks-per-node=1 --cpus-per-task=$$threads \
			./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) 999999; \
	done