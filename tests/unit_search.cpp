
#include "search.hpp"
#include "types.hpp"

#include <iostream>
#include <vector>
#include <string>
#include <stdexcept>
#include <limits>
#include <cstdlib>

namespace {
    std::size_t passed = 0;

    void check(bool condition, const std::string& name) {
        if (!condition) {
            throw std::runtime_error("FAILED: " + name);
        }

        ++passed;
        std::cout << "[PASS] " << name << '\n';
    }

    template <typename Exception, typename Function>
    void expectException(
        Function function,
        const std::string& name
    ) {
        bool caught = false;

        try {
            function();
        } catch (const Exception&) {
            caught = true;
        }

        check(caught, name);
    }
}

int main() {
    try {
        const std::vector<FileEntry> files = {
            {"/test/main.cpp", "main.cpp", ".cpp", 100},
            {"/test/main.hpp", "main.hpp", ".hpp", 200},
            {"/test/data.txt", "data.txt", ".txt", 1024},
            {"/test/sub/large.cpp", "large.cpp", ".cpp", 2048},
            {"/test/README", "README", "", 0}
        };

        // Search by name

        check(
            searchByName(files, "main").size() == 2,
            "Search by partial name"
        );

        check(
            searchByName(files, "main.cpp").size() == 1,
            "Search by full name"
        );

        check(
            searchByName(files, "unknown").empty(),
            "Nonexistent name"
        );

        // Search by extension

        check(
            searchByExtension(files, "cpp").size() == 2,
            "Extension without dot"
        );

        check(
            searchByExtension(files, ".cpp").size() == 2,
            "Extension with dot"
        );

        check(
            searchByExtension(files, "pdf").empty(),
            "Nonexistent extension"
        );

        // Search by path

        check(
            searchByPath(files, "/test/sub").size() == 1,
            "Search by directory path"
        );

        check(
            searchByPath(files, "/unknown").empty(),
            "Nonexistent path"
        );

        // Search by size

        check(
            searchBySize(files, ">100B").size() == 3,
            "Greater than"
        );

        check(
            searchBySize(files, ">=100B").size() == 4,
            "Greater than or equal"
        );

        check(
            searchBySize(files, "<100B").size() == 1,
            "Less than"
        );

        check(
            searchBySize(files, "<=100B").size() == 2,
            "Less than or equal"
        );

        check(
            searchBySize(files, "=100B").size() == 1,
            "Equal size"
        );

        check(
            searchBySize(files, "=1KB").size() == 1,
            "Kilobyte conversion"
        );

        check(
            searchBySize(files, ">=1kb").size() == 2,
            "Lowercase size unit"
        );

        check(
            searchBySize(files, "=0B").size() == 1,
            "Zero-byte file"
        );

        check(
            searchBySize(files, "=100").size() == 1,
            "Size without unit"
        );

        // Empty index

        const std::vector<FileEntry> empty;

        check(
            searchByName(empty, "main").empty(),
            "Name search in empty index"
        );

        check(
            searchByExtension(empty, "cpp").empty(),
            "Extension search in empty index"
        );

        check(
            searchBySize(empty, ">0B").empty(),
            "Size search in empty index"
        );

        check(
            searchByPath(empty, "/test").empty(),
            "Path search in empty index"
        );

        // Invalid arguments

        expectException<std::invalid_argument>([&] {
            searchByName(files, "");
        }, "Empty name");

        expectException<std::invalid_argument>([&] {
            searchByExtension(files, "");
        }, "Empty extension");

        expectException<std::invalid_argument>([&] {
            searchByPath(files, "");
        }, "Empty path");

        expectException<std::invalid_argument>([&] {
            searchBySize(files, "");
        }, "Empty size");

        expectException<std::invalid_argument>([&] {
            searchBySize(files, ">=");
        }, "Missing size value");

        expectException<std::invalid_argument>([&] {
            searchBySize(files, ">100XYZ");
        }, "Invalid size unit");

        expectException<std::invalid_argument>([&] {
            searchBySize(files, ">-100B");
        }, "Negative size");

        expectException<std::invalid_argument>([&] {
            searchBySize(files, "!100B");
        }, "Invalid operator");

        expectException<std::overflow_error>([&] {
            searchBySize(
                files,
                ">" + std::to_string(
                    std::numeric_limits<std::uintmax_t>::max()
                ) + "KB"
            );
        }, "Size multiplication overflow");

        expectException<std::out_of_range>([&] {
            searchBySize(files, ">999999999999999999999999GB");
        }, "Size parsing overflow");

        std::cout << "\nSUCCESS: "
                  << passed
                  << " unit checks passed\n";

        return EXIT_SUCCESS;

    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
}

