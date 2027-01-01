#pragma once
#include <filesystem>
#include <string>

namespace lumino_lasm {
struct ProgramImage {
    std::string bytes;
    bool native;
};
// A native canonical LMC2 image where possible; experimental legacy image
// only for assembly features that cannot currently be lowered to LMC2.
ProgramImage assemble(const std::filesystem::path& path, bool allow_legacy);
int run_legacy(const std::filesystem::path& path, const std::string& image);
}
