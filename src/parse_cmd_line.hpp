#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <optional>

enum class Arguments {
    Scan,
    Search,
    Help,
    Stats,
    Version
};

enum class SortType {
    None,
    Name, 
    Size, 
    Path
};

struct ParsedCmd {
    Arguments argument;

    std::vector<std::string> targetDirectory;
    std::optional<size_t> threads_to_run;

    std::vector<std::string> names_to_find;
    std::vector<std::string> extensions_to_find;
    std::vector<std::string> path_to_find;
    std::vector<std::string> size_to_find;

    SortType sort_type = SortType::None;
    std::optional<size_t> limit;
    bool reverse = false;
};

ParsedCmd parseCommandLine(int argc, char** argv);

