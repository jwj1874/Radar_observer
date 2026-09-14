#!/usr/bin/env python3
"""quick 3D plot of one dwell's output (from DetectionMapWriter).

reads range_doppler_map.bin + meta.txt + detections.csv from a dwell dir
and draws the range/doppler power surface with detections marked. basically
a standalone version of what the GUI used to draw live -- didn't want to
build a whole GUI just to check if the output looks sane.

Usage:
    python3 tools/visualize_dwell.py <output_dir>/dwell_000000
    python3 tools/visualize_dwell.py <output_dir>/dwell_000000 --save dwell0.png
"""
import argparse
import struct
import sys
from pathlib import Path

import numpy as np
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D  # noqa: F401 -- registers the '3d' projection

C_MPS = 299792458.0


def read_meta(meta_path: Path) -> dict:
    meta = {}
    with open(meta_path) as f:
        for line in f:
            line = line.strip()
            if not line or "=" not in line:
                continue
            key, value = line.split("=", 1)
            meta[key] = value
    return meta


def read_range_doppler_map(bin_path: Path):
    """Layout matches DetectionMapWriter::write_dwell: int32 header
    (range_bins, doppler_bins), then power_map/threshold_map (float32) and
    det_mask (int32), each range_bins*doppler_bins elements, row-major."""
    with open(bin_path, "rb") as f:
        range_bins, doppler_bins = struct.unpack("<ii", f.read(8))
        n = range_bins * doppler_bins
        power = np.frombuffer(f.read(n * 4), dtype="<f4").reshape(range_bins, doppler_bins)
        threshold = np.frombuffer(f.read(n * 4), dtype="<f4").reshape(range_bins, doppler_bins)
        det_mask = np.frombuffer(f.read(n * 4), dtype="<i4").reshape(range_bins, doppler_bins)
    return range_bins, doppler_bins, power, threshold, det_mask


def read_detections(csv_path: Path):
    detections = []
    if not csv_path.exists():
        return detections
    with open(csv_path) as f:
        next(f, None)  # header row
        for line in f:
            line = line.strip()
            if not line:
                continue
            range_bin, doppler_bin, distance_m, speed_mps, peak_power = line.split(",")
            detections.append({
                "range_bin": int(range_bin),
                "doppler_bin": int(doppler_bin),
                "distance_m": float(distance_m),
                "speed_mps": float(speed_mps),
                "peak_power": float(peak_power),
            })
    return detections


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("dwell_dir", type=Path, help="a dwell_XXXXXX directory under radar_dsp_mkl's output_dir")
    parser.add_argument("--db-floor", type=float, default=-40.0,
                         help="clip the surface at (peak dB + this value), default -40 dB")
    parser.add_argument("--save", type=Path, default=None, help="save a PNG instead of opening a window")
    args = parser.parse_args()

    bin_path = args.dwell_dir / "range_doppler_map.bin"
    meta_path = args.dwell_dir / "meta.txt"
    csv_path = args.dwell_dir / "detections.csv"

    if not bin_path.exists():
        sys.exit(f"not found: {bin_path}")

    meta = read_meta(meta_path) if meta_path.exists() else {}
    range_bins, doppler_bins, power, _threshold, _det_mask = read_range_doppler_map(bin_path)
    detections = read_detections(csv_path)

    # same range/velocity formulas as the C++ side (NaiveClusterer for range,
    # MklDopplerProcessor for velocity) -- keep these in sync if those change
    fs_hz = float(meta.get("fs_hz", 0.0))
    fc_hz = float(meta.get("fc_hz", 0.0))
    prf_hz = float(meta.get("prf_hz", 0.0))

    if fs_hz > 0:
        range_axis = np.arange(range_bins) * C_MPS / (2.0 * fs_hz)
        range_label = "Range (m)"
    else:
        range_axis = np.arange(range_bins, dtype=np.float64)
        range_label = "Range bin"

    if prf_hz > 0 and fc_hz > 0:
        lam = C_MPS / fc_hz
        fd_axis = (np.arange(doppler_bins) - doppler_bins // 2) * (prf_hz / doppler_bins)
        doppler_axis = fd_axis * lam / 2.0
        doppler_label = "Velocity (m/s)"
    else:
        doppler_axis = np.arange(doppler_bins, dtype=np.float64)
        doppler_label = "Doppler bin"

    power_db = 10.0 * np.log10(np.maximum(power, 1e-20))
    peak_db = float(power_db.max())
    power_db_clipped = np.maximum(power_db, peak_db + args.db_floor)

    range_grid, doppler_grid = np.meshgrid(range_axis, doppler_axis, indexing="ij")

    fig = plt.figure(figsize=(11, 7))
    ax = fig.add_subplot(111, projection="3d")
    surf = ax.plot_surface(range_grid, doppler_grid, power_db_clipped, cmap="viridis",
                            linewidth=0, antialiased=True, alpha=0.9)
    fig.colorbar(surf, ax=ax, shrink=0.6, label="Power (dB)")

    if detections:
        det_x = [range_axis[d["range_bin"]] for d in detections]
        det_y = [doppler_axis[d["doppler_bin"]] for d in detections]
        det_z = [10.0 * np.log10(max(d["peak_power"], 1e-20)) + 2.0 for d in detections]
        ax.scatter(det_x, det_y, det_z, color="red", s=70, marker="^", depthshade=False,
                   label=f"{len(detections)} detection(s)")
        ax.legend()

    dwell_id = meta.get("dwell_id", args.dwell_dir.name)
    ax.set_title(f"Range-Doppler map -- dwell {dwell_id}")
    ax.set_xlabel(range_label)
    ax.set_ylabel(doppler_label)
    ax.set_zlabel("Power (dB)")

    if args.save:
        fig.savefig(args.save, dpi=150)
        print(f"saved {args.save}")
    else:
        plt.show()


if __name__ == "__main__":
    main()
