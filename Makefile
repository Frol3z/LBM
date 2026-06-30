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
	python3 -m venv $(VENV)
	$(PIP) install --upgrade pip

# Install Python dependencies
install: venv
	$(PIP) install -r requirements.txt

# C++ code compilation
lbm: lbm.cpp
	mkdir -p $(OUT_FOLDER)
	mpic++ lbm.cpp -I$(INCLUDE_FOLDER) -o $(OUT_FOLDER)/lbm

# Post-process
pp:
	$(PYTHON) post_process.py \
		--pattern "$(OUT_FOLDER)/simulation_rank_*.bin" \
		--mode vorticity \
		--out simulation.mp4 \
		--fps 60

# Run the simulation & visualize result
run: install lbm
	rm -rf $(OUT_FOLDER)/simulation_rank_*.bin
	srun -N 1 --ntasks-per-node=8 ./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY)
	make pp

# Clean up
clean:
	rm -rf $(OUT_FOLDER)
