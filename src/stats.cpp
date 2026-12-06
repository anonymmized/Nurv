#include "stats.hpp"
#include "types.hpp"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <algorithm>
#include <vector>
#include <string>
#include <utility>
#include <cstdint>
#include <cstddef>

namespace {
    constexpr size_t TOP_COUNT = 5;

    std::string formatSize(std::uintmax_t bytes) {
        const char* units[] = {"B", "KB", "MB", "GB", "TB", "PB", "EB"};
        long double size = bytes;
        size_t unit = 0;
        while (size >= 1024 && unit < 6) {
            size /= 1024;
            ++unit;
        }
        std::ostringstream stream;
        if (unit == 0) {
            stream << bytes;
        } else {
            stream << std::fixed << std::setprecision(2) << size;
        }
        stream << ' ' << units[unit];
        return stream.str();
    }

    std::string formatDuration(double seconds) {
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(2);
        if (seconds < 1.0) {
            stream << seconds * 1000 << " ms";
        } else {
            stream << seconds << " s";
        }
        return stream.str();
    }
        
    template <typename T>
    void printField(const std::string& name, const T& value) {
        std::cout << std::left << std::setw(24) << name << value << '\n';
    } 

    void printTopExtensions(const std::vector<FileEntry>& files) {
        std::cout << "\nTOP EXTENSIONS\n";
        std::cout << "----------------------------------------\n";
        if (files.empty()) {
            std::cout << "No files indexed\n";
            return;
        }
        std::unordered_map<std::string, size_t> counts;
        for (const auto& file : files) {
            ++counts[file.extension];
        }
        std::vector<std::pair<std::string, size_t>> extensions(counts.begin(), counts.end());
        std::sort(extensions.begin(), extensions.end(), [](const auto& a, const auto& b) {
            if (a.second != b.second) {
                return a.second > b.second;
            }
            return a.first < b.first;
        });
        const auto count = std::min(TOP_COUNT, extensions.size());
        for (size_t i = 0; i < count; ++i) {
            const auto& [extension, amount] = extensions[i];
            double percentage = static_cast<double>(amount) / files.size() * 100.0;
            std::ostringstream percent;
            percent << std::fixed << std::setprecision(1) << percentage << '%';
            std::cout << std::left << std::setw(18) << (extension.empty() ? "(no extension)" : extension) << std::setw(10) << amount << percent.str() << '\n';
        }
    }

    void printLargestFiles(const std::vector<FileEntry>& files) {
        std::cout << "\nLARGEST FILES\n";
        std::cout << "----------------------------------------\n";
        if (files.empty()) {
            std::cout << "No files indexed\n";
            return;
        }
        std::vector<const FileEntry*> sorted;
        sorted.reserve(files.size());
        for (const auto& file : files) {
            sorted.push_back(&file);
        }
        const auto count = std::min(TOP_COUNT, sorted.size());
        std::partial_sort(sorted.begin(), sorted.begin() + count, sorted.end(), [](const FileEntry* a, const FileEntry* b) {
            if (a->size != b->size) {
                return a->size > b->size;
            }
            return a->file_path < b->file_path;
        });
        for (size_t i = 0; i < count; ++i) {
            const auto& file = *sorted[i];
            std::cout << std::left << std::setw(14) << formatSize(file.size) << file.file_path << '\n';
        }
    }
}

void printStats(const IndexData& data) {
    const auto& report = data.report;
    std::cout << "\nNURV INDEX STATISTICS\n";
    std::cout << "========================================\n";
    printField("Index version", data.index_version);
    printField("Last scan", data.scanned_at);
    printField("Files indexed", report.files.size());
    printField("Directories scanned", report.dirs_scanned);
    printField("Total size", formatSize(report.total_size));
    printField("Scan duration", formatDuration(report.scan_duration));
    printField("Errors", report.errors_count);
    
    std::cout << "\nSCAN ROOTS\n";
    std::cout << "----------------------------------------\n";
    for (const auto& directory : report.directories) {
        std::cout << " " << directory << '\n';
    }
    printTopExtensions(report.files);
    printLargestFiles(report.files);
    std::cout << '\n';
}
