#!/usr/bin/python3
"""Builds a made-up disk in testarea/files to try Disk Lens on.

Nearly every file is a hole: it claims a size and takes no space, so the whole
"disk" costs a few megabytes. Measure it by file size (--file-size, or S in the
app). Nothing outside testarea/files is read or written.
"""
import os
import pathlib
import shutil
import sys
import time

here = pathlib.Path(__file__).resolve().parent
root = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else here / "files"
marker = root / ".disklens-testarea"
if root.exists():
    # Only ever clears a folder this script made.
    if any(root.iterdir()) and not marker.exists():
        sys.exit(f"{root} wasn't made by this script, so it is left alone")
    if (root / "root").is_dir():
        (root / "root").chmod(0o700) # Locked below, which would stop the clearing.
    shutil.rmtree(root)
root.mkdir(parents=True)
marker.touch()

KB, MB, GB = 10**3, 10**6, 10**9
now = time.time()


def hole(path, size, days=20):
    file = root / path
    file.parent.mkdir(parents=True, exist_ok=True)
    with open(file, "wb") as f:
        f.truncate(int(size))
    os.utime(file, (now - days * 86400,) * 2)


def real(path, content, days=20):
    file = root / path
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_bytes(content)
    os.utime(file, (now - days * 86400,) * 2)


home = "home/alex"
for i, (name, size, days) in enumerate([("Iceland 2023", 21.4, 900), ("Wedding, full day", 38.2, 560), ("Drone over the lake", 12.9, 410),
                                        ("Garden timelapse", 7.7, 90), ("Birthday", 5.1, 45), ("Screen recording", 3.3, 12)]):
    hole(f"{home}/Videos/{name}.{'mkv' if i % 2 else 'mp4'}", size * GB, days)
for year in (2022, 2023, 2024, 2025):
    for i in range(60):
        hole(f"{home}/Pictures/{year}/DSC_{1000 + i}.NEF", (24 + i % 9) * MB, (2026 - year) * 365 + i)
        hole(f"{home}/Pictures/{year}/DSC_{1000 + i}.jpg", (4 + i % 5) * MB, (2026 - year) * 365 + i)
for artist, albums in {"Nils Frahm": 3, "Khruangbin": 4, "Björk": 5}.items():
    for album in range(albums):
        for track in range(1, 11):
            hole(f"{home}/Music/{artist}/Album {album + 1}/{track:02} Track.flac", (28 + track * 3) * MB, 700)
hole(f"{home}/Downloads/archlinux-2025.11.01-x86_64.iso", 1.4 * GB, 60)
hole(f"{home}/Downloads/ubuntu-24.04-desktop-amd64.iso", 6.1 * GB, 420)
hole(f"{home}/Downloads/project-assets.zip", 3.8 * GB, 200)
hole(f"{home}/Downloads/dataset-full.tar.gz", 9.4 * GB, 500)
hole(f"{home}/Downloads/invoice-0042.pdf", 240 * KB, 5)
for project, scale in {"storefront": 1.0, "blog": 0.4, "dashboard": 1.7, "old-portfolio": 0.6}.items():
    base = f"{home}/Code/{project}"
    for package, size in {"typescript": 66, "next": 142, "@swc/core": 118, "react-dom": 7, "esbuild": 11, "webpack": 9}.items():
        hole(f"{base}/node_modules/{package}/dist/index.js", size * scale * MB, 120)
        hole(f"{base}/node_modules/{package}/package.json", 3 * KB, 120)
    hole(f"{base}/.git/objects/pack/pack-1.pack", 90 * scale * MB, 30)
    hole(f"{base}/src/index.tsx", 14 * KB, 3)
    hole(f"{base}/package.json", 2 * KB, 30)
hole(f"{home}/Code/engine/Cargo.toml", 1 * KB, 9)
hole(f"{home}/Code/engine/src/main.rs", 40 * KB, 9)
hole(f"{home}/Code/engine/target/debug/engine", 410 * MB, 9)
hole(f"{home}/Code/engine/target/debug/deps/libengine.rlib", 2.9 * GB, 9)
hole(f"{home}/Code/engine/target/release/deps/libengine.rlib", 1.8 * GB, 9)
hole(f"{home}/Code/notebook/.venv/pyvenv.cfg", 1 * KB, 80)
hole(f"{home}/Code/notebook/.venv/lib/python3.13/site-packages/torch/lib/libtorch_cuda.so", 2.2 * GB, 80)
hole(f"{home}/Games/VMs/windows-11.qcow2", 46 * GB, 130)
hole(f"{home}/.local/share/Steam/steamapps/common/Starfall Legends/Content/pakchunk0.pak", 58 * GB, 150)
hole(f"{home}/.local/share/Steam/steamapps/common/Starfall Legends/Content/pakchunk1.pak", 24 * GB, 150)
hole(f"{home}/.local/share/Steam/steamapps/common/Tiny Harbor/harbor.pck", 2.6 * GB, 25)
hole(f"{home}/.local/share/Trash/files/old-backup.tar.zst", 14.5 * GB, 70)
hole(f"{home}/.local/share/Trash/info/old-backup.tar.zst.trashinfo", 100, 70)
hole(f"{home}/.ollama/models/blobs/sha256-llama", 19.8 * GB, 95)
hole(f"{home}/.ollama/models/blobs/sha256-qwen", 9.1 * GB, 40)
for app, size in {"chromium/Default/Cache/data_3": 2.4 * GB, "spotify/Data/blob.file": 5.2 * GB, "yay/pkgs/big.pkg.tar.zst": 1.9 * GB,
                  "thumbnails/large/a.png": 310 * MB, "huggingface/hub/model.safetensors": 7.4 * GB}.items():
    hole(f"{home}/.cache/{app}", size, 6)
hole(f"{home}/.cargo/registry/src/crates.tar", 1.3 * GB, 33)
hole(f"{home}/.config/Code/User/state.db", 420 * MB, 1)
hole(f"{home}/Documents/Thesis/thesis-final.pdf", 48 * MB, 800)
hole(f"{home}/Documents/Taxes/2024.ods", 3 * MB, 300)
for i in range(40):
    hole(f"var/cache/pacman/pkg/package-{i}-1.0-x86_64.pkg.tar.zst", (60 + i * 11) * MB, i * 9)
hole("var/log/journal/system.journal", 3.9 * GB, 0)
hole("var/lib/systemd/coredump/core.game.zst", 1.1 * GB, 14)
hole("usr/lib/libcuda.so.590", 5.6 * GB, 50)
hole("usr/share/fonts/noto.ttc", 380 * MB, 200)
hole("usr/bin/tool", 90 * MB, 50)
hole("opt/cuda/lib/libcudnn.so.9", 4.7 * GB, 100)
# A folder this user can't look into, and an empty one.
(root / "root").mkdir()
(root / "root").chmod(0)
(root / f"{home}/Empty").mkdir()

# The one set of files with something in them: real copies, for Duplicates.
photo, clip = os.urandom(1_600_000), os.urandom(2_400_000)
real(f"{home}/Pictures/Favorites/lake.png", photo, 40)
real(f"{home}/Downloads/lake (1).png", photo, 38)
real(f"{home}/Documents/Slides/lake.png", photo, 10)
real(f"{home}/Videos/Clips/intro.webm", clip, 400)
real(f"{home}/Downloads/intro.webm", clip, 390)
# The same size, but not the same thing.
real(f"{home}/Videos/Clips/outro.webm", clip[:-1] + bytes([clip[-1] ^ 1]), 400)
os.link(root / f"{home}/Videos/Clips/intro.webm", root / f"{home}/Videos/Clips/intro-linked.webm")

print(f"Made a test disk in {root}")
