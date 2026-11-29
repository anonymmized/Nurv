#include "scanner.hpp"

#include <deque>
#include <thread>
#include <mutex>
#include <queue>
#include <functional>
#include <filesystem>
#include <iostream>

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
// add function to process error_code argument
    ScanResult walkthroughDir(const std::string& targetDir) {
        ScanResult scanResult;
        std::filesystem::path fs_dir = targetDir;
        std::error_code out_ec;
        std::filesystem::directory_iterator it(fs_dir, out_ec);
        if (out_ec) {
            scanResult.errors.push_back({fs_dir, out_ec});
            return scanResult;
        }
        std::filesystem::directory_iterator end;
        while (it != end) {
            const auto& entry = *it;
            std::error_code in_ec;
            bool isDir = entry.is_directory(in_ec);
            if (in_ec) {
                scanResult.errors.push_back({entry.path(), in_ec});
            } else if (isDir) {
                scanResult.found_dirs.push_back(entry.path());
            } else {
                bool isFile = entry.is_regular_file(in_ec);
                if (in_ec) {
                    scanResult.errors.push_back({entry.path(), in_ec});
                } else if (isFile) {
                    auto file = getFileEntry(entry, in_ec);
                    if (file.has_value()) {
                        scanResult.found.push_back(file.value());
                    } else {
                        scanResult.errors.push_back({fs_dir, out_ec});
                    }
                } 
            } 
            it.increment(out_ec);
            if (out_ec) {
                scanResult.errors.push_back({fs_dir, out_ec});
                break;
            }
        }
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
            }

            {
                std::lock_guard<std::mutex> lock(data.queue_mtx);
                for (const auto& dir : scanResult.found_dirs) {
                    data.tasks.push(dir);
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

std::vector<FileEntry> scan(const std::vector<std::string>& targetDirectories) {
    NeedsForScan nfs;
    std::vector<std::thread> threads;
    std::size_t threadCount = std::thread::hardware_concurrency();
    if (threadCount == 0) {
        threadCount = 4;
    }
    for (const auto& targetDir : targetDirectories) {
        nfs.tasks.push(targetDir);
    }
    for (size_t i = 0; i < threadCount; i++) {
        threads.emplace_back(scan_once, std::ref(nfs));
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
    return std::move(nfs.final_vec);
}
