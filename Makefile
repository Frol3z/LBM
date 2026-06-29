# Paths
VENV = .venv
PYTHON = $(VENV)/bin/python
PIP = $(VENV)/bin/pip
INCLUDE_FOLDER = include
OUT_FOLDER = out

# Executable args
GRID_SIZE_X = 200
GRID_SIZE_Y = 100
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
pp: $(OUT_FOLDER)/simulation.bin
	$(PYTHON) post_process.py --file $(OUT_FOLDER)/simulation.bin --mode vorticity --out simulation.mp4 --fps 60

# Run the simulation & visualize result
run: install lbm
	rm -rf $(OUT_FOLDER)/simulation.bin
	srun ./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY)
	make pp

# TODO: remove
test: lbm
	srun -N 2 --ntasks-per-node=1 ./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY)

# Clean up
clean:
	rm -rf $(OUT_FOLDER)
