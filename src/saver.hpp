#pragma once

#include "types.hpp"
#include <vector>

void saveToJson(const ScanReport& report);
IndexData loadFromJson();
