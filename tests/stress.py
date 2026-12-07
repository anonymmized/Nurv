
import os
import sys
import json
import subprocess
import tempfile

from pathlib import Path

BINARY = Path(
    sys.argv[1] if len(sys.argv) > 1
    else "src/main"
).resolve()

THREAD_COUNTS = [1, 2, 4, 8, 16, 32, 64]

DIR_COUNT = 64
FILES_PER_DIR = 16
REPEATS = 3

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

    expected = {}

    for i in range(DIR_COUNT):
        directory = files / f"dir_{i}"
        directory.mkdir()

        for j in range(FILES_PER_DIR):
            file = directory / f"file_{j}.txt"
            size = i + j + 1

            file.write_bytes(b"a" * size)
            expected[str(file.resolve())] = size

    expected_files = len(expected)
    expected_size = sum(expected.values())

    print(f"Files: {expected_files}")
    print(f"Directories: {DIR_COUNT + 1}")
    print(f"Total size: {expected_size} bytes\n")

    passed = 0

    for threads in THREAD_COUNTS:
        for repeat in range(REPEATS):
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
                timeout=60
            )

            assert result.returncode == 0, result.stderr
            assert not result.stderr.strip(), result.stderr

            data = json.loads(index.read_text())

            assert data["files_found"] == expected_files
            assert data["directories_scanned"] == DIR_COUNT + 1
            assert data["total_size"] == expected_size
            assert data["errors_count"] == 0

            actual = {
                file["path"]: file["size"]
                for file in data["files"]
            }

            assert len(data["files"]) == len(actual)
            assert actual == expected

            passed += 1

            print(
                f"[PASS] Threads: {threads:2} | "
                f"Run: {repeat + 1}/{REPEATS} | "
                f"Time: {data['scan_duration']:.6f} s"
            )

    print(f"\nSUCCESS: {passed} stress checks passed")

