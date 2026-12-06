#include "app.hpp"
#include "scanner.hpp"
#include "types.hpp"
#include "saver.hpp"
#include "search.hpp"
#include "help_page.hpp"
#include "stats.hpp"

#include <vector>
#include <algorithm>
#include <optional>
#include <chrono>
#include <utility>
#include <iostream>
#include <filesystem>
#include <unordered_set>

namespace {
    void sortMatches(std::vector<FileEntry>& files, SortType type, bool reverse) {
        if (type == SortType::None) {
            return;
        }
        std::sort(files.begin(), files.end(), [type](const FileEntry& a, const FileEntry& b) {
            switch (type) {
                case SortType::Name:
                    if (a.name != b.name) {
                        return a.name < b.name;
                    }
                    break;
                case SortType::Size:
                    if (a.size != b.size) {
                        return a.size < b.size;
                    }
                    break;
                case SortType::Path:
                case SortType::None:
                    break;
            }
            return a.file_path < b.file_path;
        });
        if (reverse) {
            std::reverse(files.begin(), files.end());
        }
    }

    template <typename SearchFunction>
    std::vector<FileEntry> processSearch(const std::vector<FileEntry>& files, const std::vector<std::string>& targets, SearchFunction searchFunction) {
        std::vector<FileEntry> finalFound;
        std::unordered_set<std::filesystem::path> visited;
        for (const auto& target : targets) {
            auto found = searchFunction(files, target);
            for (auto& file : found) {
                if (visited.insert(file.file_path).second) {
                    finalFound.push_back(std::move(file));
                }
            }
        }
        return finalFound;
    }
    
    void printMatches(const std::vector<FileEntry>& matches, const std::optional<size_t>& limit) {
        const auto count = std::min(matches.size(), limit.value_or(matches.size()));
        std::cout << "Found " << matches.size() << " matches";
        if (count < matches.size()) {
            std::cout << " (showing " << count << ")\n";
        }
        std::cout << '\n';
        for (size_t i = 0; i < count; i++) {
            std::cout << '\t' << matches[i].file_path << '\n';
        }
    }

    template <typename T>
    struct MeasureResult {
        T result;
        std::chrono::duration<double> elapsed;
    };
    
    template <typename MeasureFunction, typename... Args>
    auto measureExecutionTime(MeasureFunction&& function, Args&&... args) {
        auto start = std::chrono::steady_clock::now();
        auto result = std::forward<MeasureFunction>(function)(std::forward<Args>(args)...);
        auto end = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = end - start;
        return MeasureResult<decltype(result)>{std::move(result), elapsed};
    }
}

void App::processAllSearches(const std::vector<FileEntry>& loaded) {
    std::vector<FileEntry> allFoundMatches = loaded;
    if (!cmd.names_to_find.empty()) {
        allFoundMatches = processSearch(allFoundMatches, cmd.names_to_find, searchByName);
    }
    if (!cmd.extensions_to_find.empty()) {
        allFoundMatches = processSearch(allFoundMatches, cmd.extensions_to_find, searchByExtension);
    }
    if (!cmd.path_to_find.empty()) {
        allFoundMatches = processSearch(allFoundMatches, cmd.path_to_find, searchByPath);
    }
    if (!cmd.size_to_find.empty()) { 
        allFoundMatches = processSearch(allFoundMatches, cmd.size_to_find, searchBySize);
    }
    sortMatches(allFoundMatches, cmd.sort_type, cmd.reverse);
    printMatches(allFoundMatches, cmd.limit);
}

void App::run() {
    if (cmd.argument == Arguments::Version) {
        std::cout << "Nurv v" << APP_VERSION << '\n';
        return;
    }
    if (cmd.argument == Arguments::Help) {
        printHelp();
        return;
    }
    if (cmd.argument == Arguments::Stats) {
        auto loaded = loadFromJson();
        printStats(loaded);
        return;
    }
    if (cmd.argument == Arguments::Scan) {
        auto scanned = measureExecutionTime(scan, cmd.targetDirectory, cmd.threads_to_run);
        scanned.result.scan_duration = scanned.elapsed.count();
        saveToJson(scanned.result);
        std::cout << "Scan completed in " << scanned.elapsed.count() << " seconds\n";
    } else if (cmd.argument == Arguments::Search) {
        auto loaded = loadFromJson();
        if (cmd.names_to_find.empty() && cmd.extensions_to_find.empty() && cmd.path_to_find.empty() && cmd.size_to_find.empty()) {
            throw std::invalid_argument("At least one filtering arguments must be selected");
        }
        processAllSearches(loaded.report.files);
    }
}
