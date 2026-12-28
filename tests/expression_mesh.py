"""Compare one neutral NIF / expression TRI pair with the C++ offline sampler.

Usage: python tests/expression_mesh.py CONVERTER CHECK NIF TRI
Requires NumPy. A position mismatch remains a failure even if the exploratory
motion comparison succeeds. No assets are modified.
"""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

import numpy as np


def read_tri(path):
    data = path.read_bytes()
    tag, v, t, q, vl, sl, uv, flags, count, static, extra, *_ = struct.unpack_from("<8s14I", data)
    if tag != b"FRTRI003" or not v or not t or flags != 1 or any((q, vl, sl, static, extra)):
        raise ValueError("unsupported expression TRI")
    base = np.frombuffer(data, "<f4", 3*v, 64).reshape(-1, 3)
    faces = np.frombuffer(data, "<u4", 3*t, 64+12*v).reshape(-1, 3)
    pos = 64 + 12*(v+t) + (8*uv + 12*t if uv else 8*v)
    channels = {}
    for _ in range(count):
        size, = struct.unpack_from("<I", data, pos)
        pos += 4
        name = data[pos:pos+size].removesuffix(b"\0").decode("ascii")
        pos += size
        scale, = struct.unpack_from("<f", data, pos)
        pos += 4
        if name in channels:
            raise ValueError("duplicate morph")
        channels[name] = np.frombuffer(data, "<i2", 3*v, pos).reshape(-1, 3).astype("f") * np.float32(scale)
        pos += 6*v
    if pos != len(data) or not np.isfinite(base).all():
        raise ValueError("invalid TRI")
    return base, faces, channels


def topology(tris, vertices):
    if tris.ndim != 2 or tris.shape[1] != 3 or tris.min() < 0 or tris.max() >= vertices:
        raise ValueError("invalid triangle table")
    return sorted(map(tuple, np.sort(tris, axis=1)))


def check_timeline(check, tri, capture, xyz, channels, folder):
    names = [k for k in ("LookLeft", "LookRight", "LookDown", "LookUp", "MoodHappy") if k in channels]
    result = folder / "timeline.bin"
    subprocess.run([check, "--timeline", tri, capture, result, *names], check=True)
    frames = np.memmap(result, mode="r", dtype="<f4").reshape(601, 5 + xyz.size)
    max_error = 0
    for frame in frames:
        left, right, x, y, smile = frame[:5]
        if not np.isfinite(frame).all() or not (0 <= left == right <= 1 and abs(x) <= .23
                                               and abs(y) <= .13 and 0 <= smile <= .22):
            raise ValueError("invalid expression frame")
        weights = dict(LookLeft=max(-x, 0), LookRight=max(x, 0),
                       LookDown=max(-y, 0), LookUp=max(y, 0), MoodHappy=smile)
        expected = xyz + (left * channels["BlinkLeft"] + right * channels["BlinkRight"])
        for name in names:
            expected += np.float32(weights[name]) * channels[name]
        max_error = max(max_error, float(np.max(np.abs(frame[5:].reshape(-1, 3) - expected))))
    return max_error


def compare(converter, check, nif, tri, folder):
    obj = folder / "neutral.obj"
    subprocess.run([converter, "extract", nif, obj], check=True, stdout=subprocess.DEVNULL)
    lines = obj.read_text(encoding="utf8").splitlines()
    xyz = np.array([s.split()[1:] for s in lines if s.startswith("v ")], dtype="<f4")
    indices = np.array([s.split()[1:] for s in lines if s.startswith("f ")], dtype=int) - 1
    base, faces, channels = read_tri(tri)
    if xyz.shape != base.shape or not np.isfinite(xyz).all():
        raise ValueError("invalid NIF positions or different vertex count")
    if topology(indices, len(xyz)) != topology(faces, len(xyz)):
        raise ValueError("triangle indices differ")
    diff = xyz.astype(float) - base
    shift = diff.mean(axis=0)
    diagonal = np.linalg.norm(np.ptp(xyz.astype(float), axis=0))
    if not diagonal:
        raise ValueError("degenerate bounds")
    errors = np.linalg.norm(diff - shift, axis=1) / diagonal
    peak, rms = errors.max(), np.sqrt(np.mean(errors**2))
    accepted = peak <= .005 and rms <= .001
    # Keep the NIF origin and any authored differences. Never replace it with the TRI base.
    capture = folder / "capture.xyz"
    xyz.tofile(capture)
    blink = channels["BlinkLeft"] + channels["BlinkRight"]
    extras = [k for k in ("MoodHappy", "BrowDownLeft", "LookLeft", "Aah") if k in channels]
    max_error = 0
    for index, names in enumerate([[], *[[k] for k in extras], extras]):
        result = folder / f"motion-{index}.xyz"
        subprocess.run([check, "--part", tri, capture, result, *names], check=True)
        frames = np.fromfile(result, "<f4").reshape(21, -1, 3)
        if not np.isfinite(frames).all() or not np.array_equal(frames[0], frames[-1]):
            raise ValueError("invalid frame or residual motion")
        for tick, frame in enumerate(frames):
            t = min(1., tick / 7., (20-tick) / 11.)
            expected = xyz + np.float32(t*t*(3-2*t)) * blink
            for name in names:
                expected += np.float32(.5) * channels[name]
            max_error = max(max_error, float(np.max(np.abs(frame - expected))))
        if not names and not np.array_equal(frames[-1], xyz):
            raise ValueError("failed to return to original vertices")
    max_error = max(max_error, check_timeline(check, tri, capture, xyz, channels, folder))
    if max_error > 2e-5:
        raise ValueError(f"pose difference {max_error}")
    movements = {k: round(float(np.linalg.norm(channels[k], axis=1).max()), 6) for k in extras}
    print(nif.name, len(xyz), len(indices), "PASS" if accepted else "POSITION_MISMATCH",
          f"max={peak:.5%} rms={rms:.5%} shift={shift.round(4)}",
          f"blink={np.linalg.norm(blink, axis=1).max():.6f} error={max_error:.3g}", movements)
    return accepted


if __name__ == "__main__":
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    with tempfile.TemporaryDirectory() as temp:
        passed = compare(*(Path(p).resolve() for p in sys.argv[1:]), Path(temp))
        raise SystemExit(0 if passed else 1)
