### Available Commands

* `make venv` : Sets up a Python 3 virtual environment (`.venv/`).
* `make install` : Installs required Python dependencies from `requirements.txt`.
* `make lbm` : Compiles the C++ source (`lbm.cpp`) with `mpic++` and OpenMP flags.
* `make pp` : Processes binary files into `simulation.mp4`.
* **`make run` : Runs the entire pipeline (setup, compile, run on Slurm, and visualize).**
* `make clean` : Removes generated binaries, the `out/` folder, and benchmark files.
* `make mpi_strong_scaling` : Submits MPI strong scaling benchmark to Slurm.
* `make mpi_weak_scaling` : Submits MPI weak scaling benchmark to Slurm.
* `make omp_strong_scaling` : Submits OpenMP strong scaling benchmark to Slurm.
* `make omp_weak_scaling` : Submits OpenMP weak scaling benchmark to Slurm.
* `make hybrid_grid` : Submits hybrid MPI+OpenMP grid benchmark to Slurm.
* `make hybrid_strong_scaling` : Submits hybrid MPI+OpenMP strong scaling benchmark to Slurm.
* `make hybrid_weak_scaling` : Submits hybrid MPI+OpenMP weak scaling benchmark to Slurm.

The simulation parameters can be adjusted at the top of the Makefile.