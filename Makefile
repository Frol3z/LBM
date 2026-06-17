# Paths
VENV = .venv
PYTHON = $(VENV)/bin/python
PIP = $(VENV)/bin/pip
INCLUDE_FOLDER = include
OUT_FOLDER = out
TMP_FOLDER = tmp

# Executable args
GRID_SIZE_X = 200
GRID_SIZE_Y = 100
ITERATIONS = 1000
SNAPSHOT_FREQUENCY = 10
LOG_FREQUENCY = 1000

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
	g++ lbm.cpp -I$(INCLUDE_FOLDER) -o $(OUT_FOLDER)/lbm

# Run the simulation & visualize result
run: install lbm
	./$(OUT_FOLDER)/lbm $(GRID_SIZE_X) $(GRID_SIZE_Y) $(ITERATIONS) $(SNAPSHOT_FREQUENCY) $(LOG_FREQUENCY)
	$(PYTHON) make_gif.py
	rm -r $(TMP_FOLDER)

# Clean up
clean:
	rm -r $(OUT_FOLDER)
	rm -r $(TMP_FOLDER)
