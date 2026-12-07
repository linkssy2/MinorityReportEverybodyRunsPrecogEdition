"""Offline comparison of real D3DCompile flags on private F3 draw-shader captures.

Run from the VS LLVM developer environment after the game has stopped:
  python tools/benchmark_shader_compile.py analysis/shader-samples --repeats 7
This never changes game shaders, compiler flags, bytecode caches or saves.
"""
import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import shutil
import statistics
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FLAGS = {"level1": 0, "level0": 1 << 14, "level3": 1 << 15, "skip": 1 << 2}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def summarize(rows, repeats):
    if len(rows) != repeats * len(FLAGS):
        raise ValueError("Incomplete benchmark sample set")
    result = {}
    for variant, flag in FLAGS.items():
        group = [row for row in rows if row["variant"] == variant]
        if sorted(int(row["round"]) for row in group) != list(range(repeats)):
            raise ValueError("Missing or repeated round")
        if any(int(row["flags1"]) != flag or int(row["flags2"]) != 0 for row in group):
            raise ValueError("Wrong compiler flags")
        valid = all(int(row["compile_hresult"]) >= 0 and int(row["reflect_hresult"]) >= 0 for row in group)
        times = [int(row["elapsed_ns"]) / 1e6 for row in group]
        result[variant] = {
            "valid": valid, "repetitions": len(group),
            "median_ms": statistics.median(times), "min_ms": min(times), "max_ms": max(times),
            "blob_bytes": sorted({int(row["blob_bytes"]) for row in group}),
            "instruction_counts": sorted({int(row["instructions"]) for row in group}),
            "temp_registers": sorted({int(row["temp_registers"]) for row in group}),
        }
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture_dir", type=Path)
    parser.add_argument("--repeats", type=int, default=7, choices=range(3, 32))
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    # This instrument must not compete with the game being measured.
    running = subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                              "if (Get-Process -Name MinorityReport -ErrorAction SilentlyContinue) { exit 1 }"],
                             capture_output=True, text=True)
    if running.returncode:
        raise SystemExit("Stop the current game session before timing compiler work.")
    captures = {}
    for path in sorted(args.capture_dir.resolve().rglob("*.hlsl")):
        match = re.fullmatch(r"(vs|ps)_[0-9A-Fa-f]{16}\.hlsl", path.name)
        if not match:
            continue
        raw = path.read_bytes()
        normalized = raw.replace(b"\r\n", b"\n")
        key = (match[1], digest(normalized))
        captures.setdefault(key, []).append({"path": str(path), "capture_sha256": digest(raw)})
    if not captures:
        raise SystemExit("No existing F3 vs_/ps_*.hlsl draw-shader captures found.")
    compiler = shutil.which("clang++")
    if not compiler:
        raise SystemExit("Use the installed VS LLVM developer environment.")
    output = args.output or ROOT / "analysis" / ("shader-compile-benchmark-" + datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ"))
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    source = ROOT / "tools/benchmark_shader_compile.cpp"
    exe = output / "benchmark.exe"
    build_args = [compiler, "-std=c++20", "-DNDEBUG", "-O2", "-fuse-ld=lld", str(source),
                  "-ld3dcompiler", "-o", str(exe)]
    built = subprocess.run(build_args, capture_output=True, text=True, timeout=90)
    (output / "build.log").write_text(built.stdout + built.stderr)
    if built.returncode:
        raise SystemExit("Benchmark helper build failed; see " + str(output / "build.log"))
    manifest = {
        "started_utc": datetime.now(timezone.utc).isoformat(), "capture_root": str(args.capture_dir.resolve()),
        "cpp_sha256": digest(source.read_bytes()), "python_sha256": digest(Path(__file__).read_bytes()),
        "helper_sha256": digest(exe.read_bytes()), "build_args": build_args,
        "compiler_toolchain": subprocess.run([compiler, "--version"], capture_output=True, text=True, check=True).stdout,
        "entry": "main", "flags2": 0, "repetitions": args.repeats,
        "policy": "Real D3DCompile only; one tiny untimed startup warmup per source; rotate flag order each round; reflection outside timed region; no GPU or production cache.",
        "cases": [],
    }
    failures = 0
    for index, ((stage, source_hash), paths) in enumerate(captures.items()):
        path = Path(paths[0]["path"])
        sample_path = output / f"{index:03d}-{stage}-{source_hash[:12]}.csv"
        run = subprocess.run([str(exe), str(path), stage, str(args.repeats), str(sample_path)],
                             capture_output=True, text=True, encoding="utf-8", timeout=max(90, args.repeats * 20))
        sample_path.with_suffix(".log").write_text(run.stdout + run.stderr, encoding="utf-8")
        metadata = dict(line.split("=", 1) for line in run.stdout.splitlines() if "=" in line)
        if int(metadata["source_bytes"]) != len(path.read_bytes().replace(b"\r\n", b"\n")):
            raise ValueError("Captured text normalization does not match the compiled source extent")
        with sample_path.open(newline="") as stream:
            results = summarize(list(csv.DictReader(stream)), args.repeats)
        dll = Path(metadata["compiler_path"])
        case = {"stage": stage, "profile": stage + "_5_0", "source_sha256": source_hash,
                "capture_paths": paths, "source_bytes": int(metadata["source_bytes"]),
                "compiler_dll": str(dll), "compiler_dll_sha256": digest(dll.read_bytes()),
                "samples": sample_path.name, "exit_code": run.returncode, "variants": results}
        manifest["cases"].append(case)
        failures += int(run.returncode != 0 or any(not result["valid"] for result in results.values()))
        # Keep completed cases if a later complex shader exceeds the bound.
        (output / "results.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
        print(f"{index+1}/{len(captures)} {path.name}: " + ", ".join(
            f"{name} {result['median_ms']:.2f}ms/{result['instruction_counts']} instructions"
            for name, result in results.items()), flush=True)
    manifest["finished_utc"] = datetime.now(timezone.utc).isoformat()
    (output / "results.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("Results: " + str(output / "results.json"))
    print("Offline compiler and emitted-instruction evidence only; GPU speed and visual equivalence are unverified.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())
