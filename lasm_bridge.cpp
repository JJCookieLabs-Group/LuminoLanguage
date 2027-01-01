#include "lasm_bridge.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>
// Keep the assembler's Value and VM types separate from Lumino's runtime.
namespace lasm_impl {
#include "lasm/Main.cpp"
}
namespace lumino_lasm {
ProgramImage assemble(const std::filesystem::path& path, bool allow_legacy) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open LASM file");
    auto source=lasm_impl::parser(input);
    if (input.bad()) throw std::runtime_error("Cannot read LASM file");
    using namespace lasm_impl;
    try {
        auto output=official::Encoder().encode(official::lower(source));
        official::validate(official::Decoder(output).decode());
        return {std::string(output.begin(),output.end()),true};
    } catch (const std::runtime_error& error) {
        const std::string what=error.what();
        bool legacy_feature=what.find("backward jumps not valid LMC2")!=std::string::npos
            ||what.find("assembler cannot lower ")!=std::string::npos
            ||what.find("only Console/math/systcm imports supported")!=std::string::npos
            ||what.find("unsupported builtin")!=std::string::npos
            ||what.find("module not imported")!=std::string::npos;
        if(!allow_legacy||!legacy_feature) throw;
        // Encoding explicitly rejects native-only syntax in legacy programs.
        auto output=encode(source);
        return {std::string(output.begin(),output.end()),false};
    }
}
int run_legacy(const std::filesystem::path& path, const std::string& image) {
    using namespace lasm_impl;
    vm machine;
    machine.directory=std::filesystem::absolute(path).parent_path();
    machine.source_loader=[](const std::filesystem::path& p) {
        std::ifstream input(p);
        if (!input) throw std::runtime_error("Cannot open LASM module");
        return parser(input);
    };
    return machine.exec(Bytes(image.begin(),image.end()));
}
}
