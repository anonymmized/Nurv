#pragma once

#include <vector>
#include <optional>

enum class Arguments {
    Scan,
    Search,
    Help,
    Threads,
    Stats
};

struct ParsedCmd {
    Arguments argument;
    std::vector<std::string> targetDirectory;
    std::optional<size_t> threads_to_run;
    std::vector<std::string> names_to_find;
    std::vector<std::string> extensions_to_find;
    std::vector<std::string> path_to_find;
    std::vector<std::string> size_to_find;
};

ParsedCmd parseCommandLine(int argc, char** argv);

