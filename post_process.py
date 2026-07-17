import argparse
import struct
import numpy as np
import imageio.v2 as imageio
import glob
import os


# Binary layout
HEADER_FMT = "IIIIIIII" # t, globalNx, globalNy, localNx, localNy, offsetX, offsetY, rank
HEADER_SIZE = struct.calcsize(HEADER_FMT)

CELL_DTYPE = np.dtype([
    ("rho", "f4"),
    ("ux", "f4"),
    ("uy", "f4"),
    ("wall", "u1"),
])


# Field computations
def compute_vorticity(ux, uy):
    duy_dx = np.gradient(uy, axis=1)
    dux_dy = np.gradient(ux, axis=0)
    return duy_dx - dux_dy


def compute_field(mode, rho, ux, uy):
    if mode == "density":
        return rho
    if mode == "velocity":
        return np.sqrt(ux * ux + uy * uy)
    if mode == "vorticity":
        return compute_vorticity(ux, uy)
    raise ValueError(f"Unknown mode: {mode}")


# Color mapping
def to_rgb(field, wall):
    field = np.nan_to_num(field)

    h, w = field.shape
    max_abs = np.max(np.abs(field)) + 1e-8
    f = np.clip(field / max_abs, -1.0, 1.0)

    img = np.zeros((h, w, 3), dtype=np.uint8)

    fluid = wall == 0
    walls = wall == 1

    img[walls] = [0, 0, 0]

    pos = (f > 0) & fluid
    img[pos, 0] = 255
    img[pos, 1] = ((1 - f[pos]) * 255).astype(np.uint8)
    img[pos, 2] = ((1 - f[pos]) * 255).astype(np.uint8)

    neg = (f <= 0) & fluid
    s = -f[neg]
    img[neg, 0] = ((1 - s) * 255).astype(np.uint8)
    img[neg, 1] = ((1 - s) * 255).astype(np.uint8)
    img[neg, 2] = 255

    return img


# Snapshot reader
def read_next_snapshot(f):
    header_bytes = f.read(HEADER_SIZE)
    if len(header_bytes) != HEADER_SIZE:
        return None

    header = struct.unpack(HEADER_FMT, header_bytes)

    t, gnx, gny, lnx, lny, ox, oy, rank = header

    expected_size = lnx * lny * CELL_DTYPE.itemsize
    data_bytes = f.read(expected_size)

    if len(data_bytes) != expected_size:
        return None

    data = np.frombuffer(data_bytes, dtype=CELL_DTYPE)
    if data.size != lnx * lny:
        return None

    data = data.reshape((lny, lnx))

    return t, gnx, gny, lnx, lny, ox, oy, rank, data


# Video builder
def build_video(input_pattern, output_file, mode, total_iterations, sec_per_iter):
    files = sorted(glob.glob(input_pattern))
    if not files:
        raise RuntimeError("No input files found")

    # Open all ranks
    streams = [open(f, "rb") for f in files]

    frames = []

    while True:
        snapshots = []

        # Read one timestep from each rank
        for f in streams:
            snap = read_next_snapshot(f)
            if snap is None:
                continue
            snapshots.append(snap)

        if not snapshots:
            break

        # Assume consistent global size
        _, gnx, gny, *_ = snapshots[0]

        rho = np.zeros((gny, gnx), dtype=np.float32)
        ux = np.zeros((gny, gnx), dtype=np.float32)
        uy = np.zeros((gny, gnx), dtype=np.float32)
        wall = np.zeros((gny, gnx), dtype=np.uint8)

        # Stitch all ranks
        for snap in snapshots:
            t, _, _, lnx, lny, ox, oy, _, data = snap

            y0, y1 = oy, oy + lny
            x0, x1 = ox, ox + lnx

            rho[y0:y1, x0:x1] = data["rho"]
            ux[y0:y1, x0:x1] = data["ux"]
            uy[y0:y1, x0:x1] = data["uy"]
            wall[y0:y1, x0:x1] = data["wall"]

        field = compute_field(mode, rho, ux, uy)
        img = to_rgb(field, wall)
        frames.append(img)

    for f in streams:
        f.close()

    num_frames = len(frames)
    if num_frames == 0:
        raise RuntimeError("No frames decoded")

    target_duration = total_iterations * sec_per_iter
    calculated_fps = max(1.0, num_frames / target_duration)
    print(f"Iterations: {total_iterations} -> Target Duration: {target_duration:.2f}s")
    print(f"Decoded {num_frames} frames. Calculated FPS: {calculated_fps:.2f}")

    imageio.mimsave(output_file, frames, fps=calculated_fps)
    print(f"Saved: {output_file}")


# CLI
def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--pattern", required=True, help="e.g. out/simulation_rank_*.bin")
    parser.add_argument("--mode", choices=["density", "velocity", "vorticity"], required=True)
    parser.add_argument("--out", default="out.mp4")
    parser.add_argument("--iterations", type=int, required=True, help="Total number of iterations of the simulation")
    parser.add_argument("--sec-per-iter", type=float, default=0.001, help="How many seconds of video per single iteration (default: 0.001)")

    args = parser.parse_args()
    build_video(args.pattern, args.out, args.mode, args.iterations, args.sec_per_iter)


if __name__ == "__main__":
    main()