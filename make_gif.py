from PIL import Image
import glob
import os

def make_gif(image_folder="./tmp", output="./out/lbm.gif", total_duration=10):
    # Collect snapshots
    files = sorted(glob.glob(os.path.join(image_folder, "*.png")),
                   key=lambda x: int(os.path.splitext(os.path.basename(x))[0]))

    if not files:
        raise ValueError("No PNG files found!")

    frames = [Image.open(f).convert("RGB") for f in files]

    duration = (total_duration / 1000) / len(frames)

    frames[0].save(
        output,
        save_all=True,
        append_images=frames[1:],
        duration=duration,  # ms per frame
        loop=0
    )

    print(f"Saved GIF: {output} ({len(frames)} frames)")

if __name__ == "__main__":
    make_gif()
