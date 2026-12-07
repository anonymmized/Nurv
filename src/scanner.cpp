#include "scanner.hpp"

#include <deque>
#include <thread>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <functional>
#include <filesystem>
#include <iostream>
#include <limits>
#include <algorithm>

namespace {
    std::optional<FileEntry> getFileEntry(const std::filesystem::directory_entry& entry, std::error_code& ec) {
        FileEntry file;
        file.file_path = std::filesystem::absolute(entry.path(), ec).lexically_normal();
        if (ec) {
            return std::nullopt;
        }
        file.name = entry.path().filename().string();
        file.extension = entry.path().extension().string();
        file.size = entry.file_size(ec);
        if (ec) {
            return std::nullopt;
        }
        return file;
    }

    bool recordError(const std::error_code& ec, const std::filesystem::path& error_path, std::vector<ScanError>& errors) {
        if (ec) {
            errors.push_back({error_path, ec});
            return true;
        }
        return false;
    }

    ScanResult walkthroughDir(const std::string& targetDir) {
        ScanResult scanResult;
        std::filesystem::path fs_dir = targetDir;
        std::error_code out_ec;
        std::filesystem::directory_iterator it(fs_dir, out_ec);
        if (recordError(out_ec, fs_dir, scanResult.errors)) {
            return scanResult;
        }
        std::filesystem::directory_iterator end;
        while (it != end) {
            const auto& entry = *it;
            std::error_code in_ec;
            bool isSymLink = entry.is_symlink(in_ec);
            if (recordError(in_ec, entry.path(), scanResult.errors)) {
            } else if (!isSymLink) {
                bool isDir = entry.is_directory(in_ec);
                if (recordError(in_ec, entry.path(), scanResult.errors)) {
                } else if (isDir) {
                    scanResult.found_dirs.push_back(entry.path());
                } else {
                    bool isFile = entry.is_regular_file(in_ec);
                    if (recordError(in_ec, entry.path(), scanResult.errors)) {
                    } else if (isFile) {
                        auto file = getFileEntry(entry, in_ec);
                        if (file.has_value()) {
                            scanResult.found.push_back(file.value());
                        } else {
                            scanResult.errors.push_back({entry.path(), in_ec});
                        }
                    } 
                } 
            }
            it.increment(out_ec);
            if (recordError(out_ec, fs_dir, scanResult.errors)) {
                break;
            }
        }
        scanResult.directory_scanned = !out_ec;
        return scanResult;
    }
}

void scan_once(NeedsForScan& data) {
    while (true) {
        bool hasTask = false;
        try {
            std::string targetDir;
            {
                std::unique_lock<std::mutex> lock(data.queue_mtx);
                data.cv.wait(lock, [&] { return data.stop || !data.tasks.empty() || data.activeWorkers == 0; });
                if (data.stop || data.tasks.empty()) {
                    break;
                }
                targetDir = data.tasks.front();
                data.tasks.pop();
                ++data.activeWorkers;
                hasTask = true;
            }
            auto scanResult = walkthroughDir(targetDir);
            {
                std::lock_guard<std::mutex> lock(data.errors_mtx);
                data.errors.insert(data.errors.end(), scanResult.errors.begin(), scanResult.errors.end());
            }
            {
                std::lock_guard<std::mutex> lock(data.final_mtx);
                data.final_vec.insert(data.final_vec.end(), scanResult.found.begin(), scanResult.found.end());
                if (scanResult.directory_scanned) {
                    ++data.dirs_scanned;
                }
            }

            {
                std::lock_guard<std::mutex> lock(data.queue_mtx);
                for (const auto& dir : scanResult.found_dirs) {
                    if (data.visited.insert(dir).second) {
                        data.tasks.push(dir);
                    }
                }
                --data.activeWorkers;
                hasTask = false;
            }
        } catch (...) {
         {
            std::lock_guard<std::mutex> lock(data.queue_mtx);
            if (!data.fatalError) {
                data.fatalError = std::current_exception();
            }
            data.stop = true;
            if (hasTask) {
                --data.activeWorkers;
            }
         }
         data.cv.notify_all();
         return;
        }
        data.cv.notify_all();
    }
}

ScanReport scan(const std::vector<std::string>& targetDirectories, const std::optional<size_t>& threads_to_run) {
    NeedsForScan nfs;
    std::vector<std::thread> threads;
    size_t threadCount;
    if (threads_to_run.has_value()) {
        threadCount = *threads_to_run;
    } else {
        threadCount = std::thread::hardware_concurrency();
    }
    if (threadCount == 0) {
        threadCount = 4;
    }
    threadCount = std::min(threadCount, MAX_THREADS);
    for (const auto& targetDir : targetDirectories) {
        std::error_code ec;
        auto dir = std::filesystem::canonical(targetDir, ec);
        if (recordError(ec, targetDir, nfs.errors)) {
            continue;
        }
        if (nfs.visited.insert(dir).second) {
            nfs.tasks.push(dir);
        }
    }
    try {
        for (size_t i = 0; i < threadCount; i++) {
            threads.emplace_back(scan_once, std::ref(nfs));
        }
    } catch (...) {
        {
            std::lock_guard<std::mutex> lock(nfs.queue_mtx);
            nfs.stop = true;
        }
        nfs.cv.notify_all();
        for (auto& thread : threads) {
            thread.join();
        }
        throw;
    }
    for (auto& thread : threads) {
        thread.join();
    }
    if (nfs.fatalError) {
        std::rethrow_exception(nfs.fatalError);
    }
    for (const auto& error : nfs.errors) {
        std::cerr << "[ERROR] " << error.error_path << ": " << error.error.message() << '\n';
    }
    if (nfs.final_vec.empty() && !nfs.errors.empty()) {
        throw std::runtime_error("Scan failed: no files indexed due to errors");
    }
    ScanReport report;
    report.files = std::move(nfs.final_vec);
    report.dirs_scanned = nfs.dirs_scanned;
    report.errors_count = nfs.errors.size();
    report.directories = targetDirectories;
    for (const auto& file : report.files) {
        if (file.size > std::numeric_limits<std::uintmax_t>::max() - report.total_size) {
            throw std::overflow_error("Total size overflow");
        }
        report.total_size += file.size;
    }
    return report;
}
