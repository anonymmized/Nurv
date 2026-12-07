# Nurv

# Nurv

![CI](https://github.com/anonymmized/Nurv/actions/workflows/ci.yml/badge.svg)
![C++](https://img.shields.io/badge/C%2B%2B-20-blue)
![Version](https://img.shields.io/badge/version-1.0.0-blue)
![Platform](https://img.shields.io/badge/platform-macOS%20%7C%20Linux-lightgrey)

A fast, lightweight, multithreaded filesystem indexer
and search utility written in modern C++20.

Nurv scans directories, stores file metadata locally,
and enables searching without repeatedly traversing
the filesystem.

## Features

- Multithreaded filesystem scanning
- Automatic worker thread detection
- Configurable thread count (1–64)
- Persistent JSON index
- Atomic index replacement
- Search by name, extension, path and size
- Combined search filters
- Result sorting and limiting
- Index statistics and largest files
- No background daemon or external server
- macOS and Linux support

## Installation

### Dependencies

- C++20-compatible compiler
- CMake 3.20+
- nlohmann/json

macOS:

```bash
brew install cmake nlohmann-json
```

Ubuntu:

```bash
sudo apt install build-essential cmake nlohmann-json3-dev
```

### Build from source

```bash
git clone https://github.com/anonymmized/Nurv.git
cd Nurv

cmake -S . -B build/release \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=OFF

cmake --build build/release --parallel
```

Install:

```bash
sudo cmake --install build/release
```

Verify installation:

```bash
nurv --version
```

## Usage

### Scan directories

```bash
nurv --scan ~/Documents
```

Scan multiple directories:

```bash
nurv --scan ~/Documents ~/Downloads
```

Specify worker thread count:

```bash
nurv --scan ~/Documents --threads 8
```

### Search files

Search by name:

```bash
nurv --search --name main
```

Search by extension:

```bash
nurv --search --ext cpp hpp
```

Search by path:

```bash
nurv --search --path Projects
```

Search by size:

```bash
nurv --search --size ">100MB"
```

Combine filters:

```bash
nurv --search --ext pdf --size ">=10MB"
```

Find the five largest PDF files:

```bash
nurv --search --ext pdf --sort size --reverse --limit 5
```

Values within a single filter use OR logic.
Different filters use AND logic.

### Index statistics

```bash
nurv --stats
```

Displays:

- Index version and last scan timestamp
- Number of indexed files and directories
- Total file size
- Scan duration and error count
- Scan roots
- Top five file extensions
- Five largest indexed files

### Commands

| Command | Alias | Description |
|---------|-------|-------------|
| --scan | -sc | Scan directories |
| --search | -sr | Search indexed files |
| --stats | -st | Display index statistics |
| --version | -v | Display application version |
| --help | -h | Display help |

## Architecture

Nurv is organized into independent components:

- **App** — command execution and orchestration
- **Parser** — command-line argument processing
- **Scanner** — concurrent filesystem traversal
- **Saver** — JSON serialization and persistence
- **Search** — file filtering
- **Stats** — index analysis and reporting

The scanner uses a shared task queue, worker threads,
mutexes and a condition variable to distribute
directory traversal tasks.

## Performance

Benchmark dataset:

- 32,768 files
- 257 directories
- Release build on macOS
- Median of five runs per thread configuration
- Warm filesystem cache

| Threads | Scan time | Total time | Speedup |
|--------:|----------:|-----------:|--------:|
| 1 | 66.11 ms | 101.51 ms | 1.00x |
| 2 | 42.15 ms | 78.85 ms | 1.57x |
| 4 | 24.57 ms | 61.07 ms | 2.69x |
| 8 | 20.44 ms | 57.35 ms | 3.23x |
| 16 | 16.17 ms | 52.41 ms | 4.09x |
| 32 | 16.30 ms | 54.62 ms | 4.06x |
| 64 | 17.24 ms | 54.63 ms | 3.84x |

Peak measured scanning throughput:
approximately 2 million file entries per second.

Results represent metadata indexing on a synthetic
dataset, not file-content reading performance.
Performance depends on hardware, filesystem,
directory structure and cache state.

Run the benchmark:

```bash
python3 benchmarks/scan.py
```

## Testing

Nurv includes:

- 31 unit checks
- 39 integration command checks
- 21 multithreading stress checks per stress run
- AddressSanitizer and UndefinedBehaviorSanitizer
  validation
- ThreadSanitizer validation

Build and run all test suites:

```bash
cmake -S . -B build/debug \
    -DCMAKE_BUILD_TYPE=Debug \
    -DBUILD_TESTING=ON

cmake --build build/debug --parallel

ctest --test-dir build/debug --output-on-failure
```

Python 3 is required for integration tests,
stress tests and benchmarks.

GitHub Actions automatically builds and tests
Debug and Release configurations on macOS and Linux.

## Index storage

macOS:

`~/Library/Application Support/Nurv/index.json`

Linux:

`~/.local/share/Nurv/index.json`

The index is stored locally. No external service
is required.

Each successful scan replaces the previous index.
Search results represent the last saved scan.

## Roadmap

### v1.0.0

- [x] Multithreaded indexing
- [x] File metadata storage
- [x] Advanced search filters
- [x] Sorting and result limits
- [x] Index statistics
- [x] Automated testing
- [x] Cross-platform CI

### Future versions

- [ ] SQLite storage
- [ ] Incremental indexing
- [ ] Filesystem change monitoring
- [ ] Advanced search expressions
- [ ] Improved memory efficiency

## License

Nurv is licensed under the MIT License.
See [LICENSE](LICENSE) for details.
