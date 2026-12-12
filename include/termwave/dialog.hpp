#pragma once
#include "termwave/core.hpp"
namespace tw {
enum class PickKind { Folder, Cover, Lyrics, Music };
struct PickResult { std::optional<fs::path> path; std::string error; std::vector<fs::path> paths; };
PickResult choose_path(PickKind kind);
fs::path path_input(std::string value);
}
