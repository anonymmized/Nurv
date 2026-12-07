
import os
import sys
import json
import copy
import subprocess
import tempfile

from pathlib import Path

BINARY = Path(sys.argv[1] if len(sys.argv) > 1
              else "src/main").resolve()

passed = 0


def run(*args, expected=0):
    global passed

    result = subprocess.run(
        [str(BINARY), *args],
        env=env,
        capture_output=True,
        text=True,
        timeout=30
    )
    
    for marker in (
        "AddressSanitizer",
        "UndefinedBehaviorSanitizer",
        "ThreadSanitizer",
        "LeakSanitizer",
        "runtime error:"
    ):
        assert marker not in result.stderr, result.stderr

    assert result.returncode == expected, (
        f"Command: {args}\n"
        f"Expected exit code: {expected}\n"
        f"Actual exit code: {result.returncode}\n"
        f"{result.stdout}\n{result.stderr}"
    )

    passed += 1
    print(f"[PASS] {' '.join(args)}")

    return result.stdout


def search_matches(args, expected_names):
    output = run("--search", *args)

    names = [
        Path(line.strip().strip('"')).name
        for line in output.splitlines()[1:]
        if line.strip()
    ]

    assert names == expected_names, (
        f"Expected: {expected_names}\n"
        f"Received: {names}"
    )


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    home = root / "home"
    files = root / "files"
    empty = root / "empty"

    home.mkdir()
    files.mkdir()
    empty.mkdir()
    (files / "nested").mkdir()

    (files / "small.cpp").write_bytes(b"a" * 3)
    (files / "large.cpp").write_bytes(b"a" * 20)
    (files / "nested" / "test.hpp").write_bytes(b"a" * 10)
    (files / "README").write_bytes(b"")

    env = os.environ.copy()
    env["HOME"] = str(home)

    if sys.platform == "darwin":
        index = (
            home / "Library/Application Support/Nurv/index.json"
        )
    else:
        index = home / ".local/share/Nurv/index.json"

    # 1. Basic commands
    run("--help")

    assert "1.0.0" in run("--version")

    run("--stats", expected=1)

    # 2. Scanning
    run("--scan", str(files), "--threads", "4")

    data = json.loads(index.read_text())

    assert data["index_version"] == 1
    assert data["files_found"] == 4
    assert data["directories_scanned"] == 2
    assert data["total_size"] == 33
    assert data["errors_count"] == 0
    assert data["scan_duration"] >= 0
    assert len(data["files"]) == 4

    print("[PASS] Index metadata")

    # 3. Statistics
    stats = run("--stats")

    assert "TOP EXTENSIONS" in stats
    assert "LARGEST FILES" in stats
    assert "33 B" in stats
    assert "(no extension)" in stats

    # 4. Search and sorting
    search_matches(
        ["--ext", "cpp", "--sort", "size"],
        ["small.cpp", "large.cpp"]
    )

    search_matches(
        ["--ext", "cpp", "--sort", "size", "--reverse"],
        ["large.cpp", "small.cpp"]
    )

    search_matches(
        ["--ext", "cpp", "hpp", "--sort", "size",
         "--reverse", "--limit", "2"],
        ["large.cpp", "test.hpp"]
    )

    search_matches(
        ["--name", "cpp", "--sort", "name"],
        ["large.cpp", "small.cpp"]
    )

    search_matches(
        ["--size", ">5B", "--sort", "size"],
        ["test.hpp", "large.cpp"]
    )

    search_matches(
        ["--ext", "cpp", "--size", ">5B"],
        ["large.cpp"]
    )

    search_matches(
        ["--ext", "nonexistent"],
        []
    )

    # 5. Invalid arguments
    invalid_commands = [
        ["--unknown"],
        ["--version", "extra"],
        ["--stats", "extra"],
        ["--scan"],
        ["--scan", str(files), "--threads", "0"],
        ["--scan", str(files), "--threads", "65"],
        ["--search", "--ext"],
        ["--search", "--limit", "5"],
        ["--search", "--ext", "cpp", "--limit", "0"],
        ["--search", "--ext", "cpp", "--limit", "-1"],
        ["--search", "--ext", "cpp", "--limit", "abc"],
        ["--search", "--ext", "cpp", "--sort", "unknown"],
        ["--search", "--ext", "cpp", "--reverse"],
    ]

    for command in invalid_commands:
        run(*command, expected=1)

    # 6. Corrupted index
    original = index.read_text()

    invalid_fields = [
        ("index_version", 999),
        ("files_found", 100),
        ("total_size", -1),
        ("total_size", 999),
        ("errors_count", -1),
        ("scan_duration", -1),
        ("directories", True),
        ("directories", [123]),
        ("scanned_at", ""),
    ]

    try:
        for field, value in invalid_fields:
            corrupted = copy.deepcopy(data)
            corrupted[field] = value

            index.write_text(json.dumps(corrupted))

            print(f"Testing invalid field: {field}")
            run("--stats", expected=1)

        index.write_text("{invalid json")
        run("--stats", expected=1)

    finally:
        index.write_text(original)

    run("--stats")

    # 7. Empty index
    run("--scan", str(empty))

    data = json.loads(index.read_text())

    assert data["files_found"] == 0
    assert data["directories_scanned"] == 1
    assert data["total_size"] == 0

    search_matches(["--ext", "cpp"], [])

    assert "No files indexed" in run("--stats")

print(f"\nSUCCESS: {passed} command checks passed")

