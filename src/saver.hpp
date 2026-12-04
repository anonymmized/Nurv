#pragma once

#include "types.hpp"
#include <vector>

void saveToJson(const ScanReport& report);
std::vector<FileEntry> loadFromJson();
