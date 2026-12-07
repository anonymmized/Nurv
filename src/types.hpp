#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <cstdint>
#include <vector>
#include <nlohmann/json.hpp>

struct FileEntry {
    std::filesystem::path file_path;
    std::string name;
    std::string extension;
    std::uintmax_t size;
};

struct ScanReport {
    std::vector<FileEntry> files;
    std::vector<std::string> directories;
    size_t dirs_scanned = 0;
    std::uintmax_t total_size = 0;
    size_t errors_count = 0;
    double scan_duration = 0.0;
};

struct IndexData {
    int index_version = 0;
    std::string scanned_at;
    ScanReport report;
};

void to_json(nlohmann::json& json, const FileEntry& file);
void from_json(const nlohmann::json& json, FileEntry& file);

inline constexpr int INDEX_VERSION = 1;
inline constexpr size_t MAX_THREADS = 64;
inline constexpr std::string_view APP_VERSION = "1.0.0";
inline constexpr std::string      SAVE_FILE_NAME  = "index.json";
inline constexpr std::string_view LINUX_SAVE_PATH = ".local/share/Nurv/";
inline constexpr std::string_view MACOS_SAVE_PATH = "Library/Application Support/Nurv/";
