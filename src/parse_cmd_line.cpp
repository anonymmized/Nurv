#include "parse_cmd_line.hpp"

#include <unordered_map>
#include <system_error>
#include <filesystem>
#include <stdexcept>
#include <charconv>
#include <iostream>
#include <string>

namespace {
    constexpr std::size_t MAX_THREADS = 64;

    enum class SearchFilter {
        None,
        Name,
        Extension,
        Path,
        Size
    };
};

ParsedCmd parseCommandLine(int argc, char** argv) {
    if (argc < 2) {
        throw std::invalid_argument("Not enough arguments");
    }
    static const std::unordered_map<std::string, Arguments> commands = {
        {"--scan", Arguments::Scan},
        {"-sc", Arguments::Scan},
        {"--search", Arguments::Search},
        {"-sr", Arguments::Search},
        {"-h", Arguments::Help},
        {"--help", Arguments::Help},
        {"--stats", Arguments::Stats},
        {"-st", Arguments::Stats},
        {"--version", Arguments::Version},
        {"-v", Arguments::Version}
    };
    auto it = commands.find(argv[1]);
    if (it == commands.end()) {
        throw std::invalid_argument("There is no argument: " + std::string(argv[1]));
    }
    ParsedCmd cmd;
    cmd.argument = it->second;
    if (cmd.argument == Arguments::Version) {
        if (argc != 2) {
            throw std::invalid_argument("Usage: nurv --version");
        }
        return cmd;
    }
    if (cmd.argument == Arguments::Help) {
        return cmd;
    }
    if (cmd.argument == Arguments::Stats) {
        if (argc != 2) {
            throw std::invalid_argument("Usage: nurv --stats");
        }
        return cmd;
    }
    if (cmd.argument == Arguments::Scan && argc < 3) {
        throw std::invalid_argument("Usage: nurv --scan <path>");
    }
    if (cmd.argument == Arguments::Search && argc < 3) {
        throw std::invalid_argument("Usage: nurv --search <filter> <value>");
    }
    if (argc >= 3 && cmd.argument == Arguments::Scan) {
        for (int i = 2; i < argc; i++) {
            std::string arg = argv[i];
            if (arg == "--threads" || arg == "-th") {
                if (i+1 >= argc) {
                    throw std::invalid_argument("Number of threads missing");
                }
                if (cmd.threads_to_run.has_value()) {
                    throw std::invalid_argument("Duplicate threads argument");
                }
                std::string possible_arg = argv[++i];
                size_t threads_count;
                auto [ptr, ec] = std::from_chars(possible_arg.data(), possible_arg.data() + possible_arg.size(), threads_count);
                if (ec == std::errc{} && ptr == possible_arg.data() + possible_arg.size() && threads_count > 0) {
                    if (threads_count > MAX_THREADS) {
                        throw std::invalid_argument("Maximum number of threads is 64");
                    }
                    cmd.threads_to_run = threads_count;
                } else {
                    throw std::invalid_argument("Incorrect number");
                }
                continue;
            }
            std::filesystem::path target = std::string(argv[i]);
            std::error_code ec;
            bool isDir = std::filesystem::is_directory(target, ec);
            if (ec) {
                throw std::filesystem::filesystem_error("Failed to check directory", target, ec);
            }
            if (!isDir) {
                throw std::invalid_argument("Not a directory: " + target.string());
            }
            cmd.targetDirectory.push_back(std::string(argv[i]));
        }
        if (cmd.targetDirectory.empty()) {
            throw std::invalid_argument("No directories specified");
        }
    } else if (cmd.argument == Arguments::Search) {
        static const std::unordered_map<std::string, SearchFilter> filters = {
            {"--name", SearchFilter::Name},
            {"--ext", SearchFilter::Extension},
            {"--path", SearchFilter::Path},
            {"--size", SearchFilter::Size}
        };
        static const std::unordered_map<std::string, SortType> sortTypes = {
            {"name", SortType::Name},
            {"size", SortType::Size},
            {"path", SortType::Path}
        };
        bool hasValue = false;
        bool hasFilter = false;
        SearchFilter current = SearchFilter::None;
        for (int i = 2; i < argc; i++) {
            std::string arg = argv[i];
            auto it = filters.find(arg);
            if (it != filters.end()) {
                if (current != SearchFilter::None && !hasValue) {
                    throw std::invalid_argument("Filter value missing");
                }
                current = it->second;
                hasValue = false;
                continue;
            }
            if (arg == "--sort" || arg == "--limit" || arg == "--reverse") {
                if (current != SearchFilter::None && !hasValue) {
                    throw std::invalid_argument("Filter value missing");
                }
                current = SearchFilter::None;
                hasValue = false;
                if (arg == "--sort") {
                    if (cmd.sort_type != SortType::None) {
                        throw std::invalid_argument("Duplicate sort argument");
                    }
                    if (i + 1 >= argc) {
                        throw std::invalid_argument("Sort type missing");
                    }
                    std::string value = argv[++i];
                    auto sortIt = sortTypes.find(value);
                    if (sortIt == sortTypes.end()) {
                        throw std::invalid_argument("Invalid sort type. Use: name, size, path");
                    }
                    cmd.sort_type = sortIt->second;
                } else if (arg == "--limit") {
                    if (cmd.limit.has_value()) {
                        throw std::invalid_argument("Duplicate limit argument");
                    }
                    if (i + 1 >= argc) {
                        throw std::invalid_argument("Limit value missing");
                    }
                    std::string value = argv[++i];
                    size_t limit = 0;
                    auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), limit);
                    if (ec != std::errc{} || ptr != value.data() + value.size() || limit == 0) {
                        throw std::invalid_argument("Limit must be a positive integer");
                    }
                    cmd.limit = limit;
                } else if (arg == "--reverse") {
                    if (cmd.reverse) {
                        throw std::invalid_argument("Duplicate reverse argument");
                    }
                    cmd.reverse = true;
                }
                continue;
            }
            if (arg.starts_with("-")) {
                throw std::invalid_argument("Unknown search flag: " + arg);
            }
            if (arg.empty()) {
                throw std::invalid_argument("Filter value cannot be empty");
            }
            switch (current) {
                case SearchFilter::Name:
                    cmd.names_to_find.push_back(arg);
                    break;
                case SearchFilter::Extension:
                    cmd.extensions_to_find.push_back(arg);
                    break;
                case SearchFilter::Path:
                    cmd.path_to_find.push_back(arg);
                    break;
                case SearchFilter::Size:
                    cmd.size_to_find.push_back(arg);
                    break;
                case SearchFilter::None:
                    throw std::invalid_argument("Search filter missing");
            }
            hasValue = true;
            hasFilter = true;
        }
        if (current != SearchFilter::None && !hasValue) {
            throw std::invalid_argument("Filter value missing");
        }
        if (!hasFilter) {
            throw std::invalid_argument("At least one search filter is required");
        }
        if (cmd.reverse && cmd.sort_type == SortType::None) {
            throw std::invalid_argument("--reverse requires --sort");
        }
    }
    return cmd;
}
