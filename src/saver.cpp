#include "saver.hpp"
#include "types.hpp"

#include <string>
#include <cmath>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <stdexcept>
#include <unistd.h>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <cstdlib>
#include <cerrno>
#include <system_error>
#include <nlohmann/json.hpp>

namespace {
    std::filesystem::path createTempDir(const std::filesystem::path& parent) {
        std::string pattern = (parent / "tmp.XXXXXX").string();
        if (::mkdtemp(pattern.data()) == nullptr) {
            throw std::system_error(errno, std::generic_category(), "Failed to create temporary directory");
        }
        return std::filesystem::path(pattern);
    }

    std::filesystem::path detectIndexPath() {
        const char* home_dir = std::getenv("HOME");
        if (home_dir == nullptr) {
            throw std::runtime_error("HOME environment variable not found");
        }
        #if defined (__APPLE__) && defined (__MACH__)
            return std::filesystem::path(home_dir) / MACOS_SAVE_PATH;
        #else 
            return std::filesystem::path(home_dir) / LINUX_SAVE_PATH;
        #endif
    }

    std::string getCurrentDateTime() {
        auto now = std::chrono::system_clock::now();
        std::time_t time = std::chrono::system_clock::to_time_t(now);
        std::tm utc{};
        if (::gmtime_r(&time, &utc) == nullptr) {
            throw std::runtime_error("Failed to get UTC time");
        }
        std::ostringstream stream;
        stream << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
        return stream.str();
    }

    void createDir(const std::filesystem::path& saveDir) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
        if (ec) {
            throw std::runtime_error("Failed to create directory: " + saveDir.string());
        }
        std::cout << "Dir was created\n";
    }

    bool dirIsCreated() {
        std::filesystem::path saveDir = detectIndexPath();
        if (std::filesystem::is_directory(saveDir)) {
            return true;
        } else {
            return false;
        }
    }

    nlohmann::json getLoadedJson(const ScanReport& scanReport) {
        nlohmann::json jsonContent;
        jsonContent["index_version"] = INDEX_VERSION;
        jsonContent["scanned_at"] = getCurrentDateTime();
        jsonContent["directories"] = scanReport.directories;
        jsonContent["files_found"] = scanReport.files.size();
        jsonContent["directories_scanned"] = scanReport.dirs_scanned;
        jsonContent["total_size"] = scanReport.total_size;
        jsonContent["errors_count"] = scanReport.errors_count;
        jsonContent["scan_duration"] = scanReport.scan_duration;
        jsonContent["files"] = scanReport.files;
        return jsonContent;
    }

    nlohmann::json loadJsonFromFile(const std::filesystem::path& path) {
        std::ifstream file(path);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + path.string());
        }
        std::string line;
        std::string content;
        while (std::getline(file, line)) {
            content += line;
            content += '\n';
        }
        if (file.bad() || !file.eof()) {
            throw std::runtime_error("Failed to read index: " + path.string());
        }
        try {
            return nlohmann::json::parse(content);
        } catch (const nlohmann::json::exception& e) {
            throw std::runtime_error("Invalid index JSON: " + std::string(e.what()));
        }
    }

}

void to_json(nlohmann::json& json, const FileEntry& file) {
    json = {{"path", file.file_path.string()}, {"name", file.name}, {"extension", file.extension}, {"size", file.size}};
}

void from_json(const nlohmann::json& json, FileEntry& file) {
    if (!json.is_object()) {
        throw std::runtime_error("Invalid file entry");
    }
    if (!json.contains("path") || !json.contains("name") || !json.contains("extension") || !json.contains("size")) {
        throw std::runtime_error("Missing file entry fields");
    }
    if (!json.at("path").is_string() || !json.at("name").is_string() || !json.at("extension").is_string()) {
        throw std::runtime_error("Invalid file entry types");
    }
    if (!json.at("size").is_number_unsigned()) {
        throw std::runtime_error("Invalid file size");
    }
    file.file_path = json.at("path").get<std::string>();
    file.name = json.at("name").get<std::string>();
    file.extension = json.at("extension").get<std::string>();
    file.size = json.at("size").get<std::uintmax_t>();
    if (file.file_path.empty() || file.name.empty()) {
        throw std::runtime_error("Empty file path or name");
    }
}

void saveToJson(const ScanReport& report) {
    std::filesystem::path path_to_save = detectIndexPath();
    if (!dirIsCreated()) {
        createDir(path_to_save);
    }
    nlohmann::json loadedJson = getLoadedJson(report);
    std::filesystem::path file_path = path_to_save / SAVE_FILE_NAME;
    auto temp_dir = createTempDir(path_to_save);
    auto temp_path = temp_dir / SAVE_FILE_NAME;
    temp_path += ".tmp";
    try {
        std::ofstream file(temp_path);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + temp_path.string());
        }
        file << loadedJson.dump(4);
        if (file.fail()) {
            throw std::runtime_error("Failed to write index");
        }
        file.flush();
        if (file.fail()) {
            throw std::runtime_error("Failed to flush index");
        }
        file.close();
        if (file.fail()) {
            throw std::runtime_error("Failed to close index");
        }
        std::filesystem::rename(temp_path, file_path);
    } catch (...) {
        std::error_code ec;
        std::filesystem::remove_all(temp_dir, ec);
        throw;
    }
    std::error_code ec;
    std::filesystem::remove(temp_dir, ec);
    std::cout << "All information about the files was saved to the file " << file_path.string() << '\n';
}

IndexData loadFromJson() {
    std::filesystem::path path_from_load = detectIndexPath();
    if (!dirIsCreated()) {
        throw std::runtime_error("There is no Nurv index directory");
    }
    std::filesystem::path file_path = path_from_load / SAVE_FILE_NAME;
    auto loadedFiles = loadJsonFromFile(file_path);
    if (!loadedFiles.is_object()) {
        throw std::runtime_error("Invalid index structure");
    }
    if (!loadedFiles.contains("files") || !loadedFiles.contains("files_found")) {
        throw std::runtime_error("Missing index fields");
    }
    if (!loadedFiles.at("files").is_array() || !loadedFiles.at("files_found").is_number_unsigned()) {
        throw std::runtime_error("Invalid index field types");
    }
    if (loadedFiles.at("files_found").get<std::uintmax_t>() != loadedFiles.at("files").size()) {
        throw std::runtime_error("Index file count mismatch");
    }
    if (!loadedFiles.contains("index_version") || !loadedFiles.at("index_version").is_number_unsigned()) {
        throw std::runtime_error("Invalid index version. Please rescan");
    }
    if (loadedFiles.at("index_version") != INDEX_VERSION) {
        throw std::runtime_error("Unsupported index version. Please rescan");
    }
    if (!loadedFiles.contains("scanned_at") || !loadedFiles.at("scanned_at").is_string() || loadedFiles.at("scanned_at").get<std::string>().empty()) {
        throw std::runtime_error("Invalid scan timestamp");
    }
    if (!loadedFiles.contains("directories") || !loadedFiles.at("directories").is_array()) {
        throw std::runtime_error("Invalid scan directories");
    }
    for (const auto& directory : loadedFiles.at("directories")) {
        if (!directory.is_string() || directory.get<std::string>().empty()) {
            throw std::runtime_error("Invalid directory path");
        }
    }
    for (const auto* field : {"directories_scanned", "total_size", "errors_count"}) {
        if (!loadedFiles.contains(field) || !loadedFiles.at(field).is_number_unsigned()) {
            throw std::runtime_error("Invalid index field: " + std::string(field));
        }
    }
    if (!loadedFiles.contains("scan_duration") || !loadedFiles.at("scan_duration").is_number()) {
        throw std::runtime_error("Invalid scan duration");
    }
    double duration = loadedFiles.at("scan_duration").get<double>();
    if (!std::isfinite(duration) || duration < 0.0) {
        throw std::runtime_error("Invalid scan duration");
    }
    for (const auto* field : {"directories_scanned", "errors_count"}) {
        if (loadedFiles.at(field).get<std::uintmax_t>() > std::numeric_limits<size_t>::max()) {
            throw std::runtime_error("Index field overflow: " + std::string(field));
        }
    }
    IndexData data;
    data.index_version = loadedFiles.at("index_version").get<int>();
    data.scanned_at = loadedFiles.at("scanned_at").get<std::string>();
    data.report.files = loadedFiles.at("files").get<std::vector<FileEntry>>();
    data.report.directories = loadedFiles.at("directories").get<std::vector<std::string>>();
    data.report.dirs_scanned = loadedFiles.at("directories_scanned").get<size_t>();
    data.report.total_size = loadedFiles.at("total_size").get<std::uintmax_t>();
    data.report.errors_count = loadedFiles.at("errors_count").get<size_t>();
    data.report.scan_duration = loadedFiles.at("scan_duration").get<double>();
    std::uintmax_t calculatedSize = 0;
    for (const auto& file : data.report.files) {
        if (file.size > std::numeric_limits<std::uintmax_t>::max() - calculatedSize) {
            throw std::overflow_error("Index total size overflow");
        }
        calculatedSize += file.size;
    }
    if (calculatedSize != data.report.total_size) {
        throw std::runtime_error("Index total size mismatch");
    }
    return data;
}
