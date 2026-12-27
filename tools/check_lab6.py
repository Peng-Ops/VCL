"""Exercise the actual Lab 6 renderer in a temporary working directory.

Needs Pillow, a display server and a working OpenGL 4.1 driver.
"""

import argparse
import hashlib
import itertools
from pathlib import Path
import re
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageStat


STYLES = ["original", "vangogh", "oil", "cartoon", "npr-pbr"]
SCENES = range(1, 7)
VIEWS = range(1, 5)


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def inspect(path, size, manga=False):
    with Image.open(path) as img:
        img.load()
        require(img.format == "PNG" and img.mode == "RGB", f"Bad format in {path}")
        require(img.size == size, f"Expected {size} in {path}, got {img.size}")
        luma = ImageStat.Stat(img.convert("L"))
        require(4 < luma.mean[0] < 251 and luma.stddev[0] > 5, f"Flat frame in {path}")
        red, green, blue = img.split()
        gray = not (ImageChops.difference(red, green).getbbox()
                    or ImageChops.difference(green, blue).getbbox())
        require(gray == manga, f"Unexpected color mode in {path}")
        return hashlib.sha256(img.tobytes()).digest()


def check(exe, root, msaa):
    def run(*args, fail=False):
        result = subprocess.run([str(exe), *args], cwd=root, encoding="utf-8", errors="replace",
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
        if (result.returncode != 0) != fail or (fail and "Usage: lab6" not in result.stdout):
            raise AssertionError(f"{args} returned {result.returncode}\n{result.stdout}")
        if not fail and re.search(r"\[(error|warning|critical)\]", result.stdout, re.I):
            raise AssertionError(result.stdout)
        return result.stdout

    require("--gallery" in run("--help"), "Missing help")
    for invalid in [
        ["--scene", "0"], ["--view", "5"], ["--scene", "2x"], ["--size", "640x0"],
        ["--msaa", "3"], ["--time", "nan", "--capture", "x.png"], ["--time", "2"],
        ["--benchmark", "0"], ["--capture"], ["--capture", "--gallery", "dir"],
        ["--capture", "x.png", "--gallery", "dir"], ["--capture", "wrong.jpg"],
        ["--original", "--cartoon"], ["--unknown"],
    ]:
        run(*invalid, fail=True)

    # Odd dimensions stress RGB pack alignment and half/quarter-sized targets.
    size = (641, 401)
    settings = ["--size", "641x401", "--time", "2.75"]
    names = {f"scene{s}-view{v}.png" for s, v in itertools.product(SCENES, VIEWS)}
    distinct = set()
    for style in STYLES:
        run("--" + style, *settings, "--gallery", style)
        folder = root / style
        require({p.name for p in folder.iterdir()} == names, f"Incomplete {style} gallery")
        frames = {inspect(folder / name, size, style == "npr-pbr") for name in names}
        require(len(frames) == len(names) and frames.isdisjoint(distinct), f"Duplicate in {style}")
        distinct.update(frames)
        print(f"{style}: {len(frames)} distinct frames", flush=True)

    # No UI, previous view, DPI or clock state should affect a still.
    run(*settings, "--scene", "5", "--view", "2", "--capture", "导出测试/列车 2")
    single = inspect(root / "导出测试/列车 2.png", size)
    require(single == inspect(root / "original/scene5-view2.png", size), "Capture/gallery mismatch")
    run("--scene", "5", "--view", "2", "--size", "641x401", "--capture", "start.png")
    require(single != inspect(root / "start.png", size), "Time does not change the train scene")

    run("--view", "3", "--gallery", "column", "--monet", *settings)
    require({p.name for p in (root / "column").iterdir()} ==
            {f"scene{s}-view3.png" for s in SCENES}, "View filter failed")
    for path in (root / "column").iterdir():
        require(inspect(path, size) == inspect(root / "oil" / path.name, size), f"Mismatch in {path}")

    samples = ["--msaa", str(msaa)]
    run("--scene", "3", "--gallery", "coast", "--cartoon", *settings, *samples)
    require({p.name for p in (root / "coast").iterdir()} ==
            {f"scene3-view{v}.png" for v in VIEWS}, "Scene filter failed")
    run("--scene", "3", "--view", "4", "--capture", "coast.png", "--genshin", *settings, *samples)
    require(inspect(root / "coast.png", size) == inspect(root / "coast/scene3-view4.png", size),
            "MSAA or alias mismatch")
    if msaa > 1:
        require(inspect(root / "coast.png", size) != inspect(root / "cartoon/scene3-view4.png", size),
                "MSAA has no effect")
    for style in STYLES:
        log = run("--" + style, "--scene", "4", "--view", "2", "--size", "641x401", "--benchmark", "16")
        require(re.search(r"16 frames \| [0-9.]+ ms/frame", log), f"Benchmark failed for {style}")
    print(f"Passed: {len(distinct)} images, captures, filters, animation, {msaa}x sampling and benchmarks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--msaa", type=int, choices=(1, 2, 4, 8), default=4)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="lab6-") as temp:
        check(args.executable.resolve(strict=True), Path(temp), args.msaa)
