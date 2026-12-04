#pragma once

#include "parse_cmd_line.hpp"
#include "types.hpp"

#include <vector>
#include <string>
#include <system_error>
#include <optional>
#include <filesystem>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <exception>
#include <cstddef>
#include <unordered_set>

struct ScanError {
    std::filesystem::path error_path;
    std::error_code error;
};

struct ScanResult {
    std::vector<FileEntry> found;
    std::vector<ScanError> errors;
    std::vector<std::filesystem::path> found_dirs;
    bool directory_scanned = false;
};

struct NeedsForScan {
    std::vector<FileEntry> final_vec;
    std::queue<std::filesystem::path> tasks;
    std::unordered_set<std::filesystem::path> visited;
    std::vector<ScanError> errors;
    std::mutex final_mtx;
    std::mutex queue_mtx;
    std::mutex errors_mtx;
    std::condition_variable cv;
    size_t activeWorkers = 0;
    size_t dirs_scanned = 0;
    std::exception_ptr fatalError = nullptr;
    bool stop = false;
};

ScanReport scan(const std::vector<std::string>& targetDirectories, const std::optional<size_t>& threads_to_run);
