#include "app.hpp"
#include "scanner.hpp"
#include "types.hpp"
#include "saver.hpp"
#include "search.hpp"
#include "help_page.hpp"

#include <vector>
#include <chrono>
#include <utility>
#include <iostream>
#include <filesystem>
#include <unordered_set>

namespace {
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
    
    void printMatches(const std::vector<FileEntry>& matches) {
        std::cout << "Found " << matches.size() << " matches\n";
        for (const auto& match : matches) {
            std::cout << '\t' << match.file_path << '\n';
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
    printMatches(allFoundMatches);
}

void App::run() {
    if (cmd.argument == Arguments::Help) {
        printHelp();
        return;
    }
    if (cmd.argument == Arguments::Scan) {
        auto scanned = measureExecutionTime(scan, cmd.targetDirectory, cmd.threads_to_run);
        if (scanned.result.empty()) {
            throw std::runtime_error("There is no files in directory");
        }
        saveToJson(scanned.result);
        std::cout << "Scan completed in " << scanned.elapsed.count() << " seconds\n";
    } else if (cmd.argument == Arguments::Search) {
        std::vector<FileEntry> loaded = loadFromJson();
        if (loaded.empty()) {
            throw std::runtime_error("There are no scanning sessions before");
        }
        if (cmd.names_to_find.empty() && cmd.extensions_to_find.empty() && cmd.path_to_find.empty() && cmd.size_to_find.empty()) {
            throw std::invalid_argument("At least one filtering arguments must be selected");
        }
        processAllSearches(loaded);
    }
}
