#pragma once
#include "termwave/core.hpp"
#include <span>

namespace tw {
bool atomic_bytes(const fs::path& path, std::span<const unsigned char> bytes, std::string& error);
}
