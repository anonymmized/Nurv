
import os
import json
import sys
import time
import subprocess
import tempfile
import statistics

from pathlib import Path

BINARY = Path("build/release/nurv").resolve()

THREADS = [1, 2, 4, 8, 16, 32, 64]

DIR_COUNT = 256
FILES_PER_DIR = 128
REPEATS = 5

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    home = root / "home"
    files = root / "files"

    home.mkdir()
    files.mkdir()

    env = os.environ.copy()
    env["HOME"] = str(home)

    if sys.platform == "darwin":
        index = home / "Library/Application Support/Nurv/index.json"
    else:
        index = home / ".local/share/Nurv/index.json"

    print("Generating test files...")

    for i in range(DIR_COUNT):
        directory = files / f"dir_{i}"
        directory.mkdir()

        for j in range(FILES_PER_DIR):
            (directory / f"file_{j}.txt").write_bytes(b"test")

    total_files = DIR_COUNT * FILES_PER_DIR

    def scan(threads):
        start = time.perf_counter()

        result = subprocess.run(
            [
                str(BINARY),
                "--scan",
                str(files),
                "--threads",
                str(threads)
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=120
        )

        elapsed = time.perf_counter() - start

        assert result.returncode == 0, result.stderr

        data = json.loads(index.read_text())

        assert data["files_found"] == total_files
        assert data["directories_scanned"] == DIR_COUNT + 1
        assert data["total_size"] == total_files * 4
        assert data["errors_count"] == 0

        return data["scan_duration"], elapsed

    results = {
        threads: {"scan": [], "total": []}
        for threads in THREADS
    }

    print(f"Files: {total_files}")
    print(f"Directories: {DIR_COUNT + 1}")

    # Warm-up
    scan(1)

    for repeat in range(REPEATS):
        for threads in THREADS:
            scan_time, total_time = scan(threads)

            results[threads]["scan"].append(scan_time)
            results[threads]["total"].append(total_time)

            print(
                f"Run {repeat + 1}/{REPEATS} | "
                f"Threads: {threads:2} | "
                f"Scan: {scan_time:.6f} s | "
                f"Total: {total_time:.6f} s"
            )

    baseline = statistics.median(results[1]["scan"])

    print("\nBENCHMARK RESULTS")
    print("-" * 60)

    print(
        f"{'Threads':<10}"
        f"{'Scan time':<16}"
        f"{'Total time':<16}"
        f"{'Speedup':<10}"
    )

    for threads in THREADS:
        scan_time = statistics.median(
            results[threads]["scan"]
        )

        total_time = statistics.median(
            results[threads]["total"]
        )

        speedup = baseline / scan_time

        print(
            f"{threads:<10}"
            f"{scan_time:<16.6f}"
            f"{total_time:<16.6f}"
            f"{speedup:.2f}x"
        )

    best = min(
        THREADS,
        key=lambda n: statistics.median(results[n]["scan"])
    )

    print(f"\nOptimal thread count: {best}")

