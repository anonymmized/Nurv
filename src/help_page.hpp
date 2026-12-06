#pragma once

#include <iostream>

inline void printHelp() {
    std::cout << R"(
Nurv — Multithreaded File System Indexer

USAGE:
    nurv <command> [options]

COMMANDS:
    --scan,   -sc    Scan and index directories
    --search, -sr    Search files in the saved index
    --stats,   -st   Display index statistics
    --version, -v    Display application version
    --help,   -h     Display this help page

SCAN OPTIONS:
    <path>           One or more directories to scan
    --threads, -th   Number of worker threads
                     Default: automatic detection

SEARCH OPTIONS:
    --name <name>    Search by file name
    --ext  <ext>     Search by file extension
    --path <path>    Search by file path
    --size <size>    Search by file size
    --sort <type>    Sort by name, size or path
    --reverse        Reverse sorting order
    --limit <n>      Limit displayed results

SIZE OPERATORS:
    >                Greater than
    >=               Greater than or equal to
    <                Less than
    <=               Less than or equal to
    =                Equal to

SIZE UNITS:
    B, KB, MB, GB    (1024-based)

SEARCH LOGIC:
    Values within one filter are combined using OR.
    Different filters are combined using AND.

EXAMPLES:
    nurv --scan ~/Documents
    nurv --scan ~/Documents ~/Downloads --threads 8
    nurv --search --name main
    nurv --search --ext cpp hpp
    nurv --search --size ">100MB"
    nurv --search --ext pdf --size ">=10MB"
    nurv --search --name config --path Projects

)";
}
