#pragma once
#include <array>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>
#include <set>
#include <optional>

namespace lpr {
using Version=std::array<int,3>;
inline Version version(const std::string& s) {
    static const std::regex re(R"((0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5}))");
    std::smatch m;
    if(!std::regex_match(s,m,re)) throw std::runtime_error("Invalid registry version: "+s);
    return {std::stoi(m[1]),std::stoi(m[2]),std::stoi(m[3])};
}
inline bool matches(const std::string& range, Version runtime) {
    static const std::regex re(R"(>=([^ ]+) <([^ ]+))");
    std::smatch m;
    if(!std::regex_match(range,m,re)) throw std::runtime_error("Invalid Lumino range: "+range);
    auto lo=version(m[1]), hi=version(m[2]);
    if(lo>=hi) throw std::runtime_error("Empty Lumino range: "+range);
    return lo<=runtime && runtime<hi;
}
struct Variant {
    std::string version, lumino, file, sha256, platform, abi;
};
inline void validate(const Variant& v) {
    version(v.version);
    matches(v.lumino,{0,0,0});
    static const std::regex filename(R"([A-Za-z0-9][A-Za-z0-9_.-]{0,127}\.lmpkg)");
    static const std::regex digest("[0-9a-f]{64}");
    if(!std::regex_match(v.file,filename)||v.file.find("..")!=std::string::npos)
        throw std::runtime_error("Invalid registry filename: "+v.file);
    if(!std::regex_match(v.sha256,digest)) throw std::runtime_error("Invalid package SHA-256");
    if(v.platform.empty()!=v.abi.empty()) throw std::runtime_error("Native variant requires platform and ABI");
}
inline bool compatible(const Variant& v, Version runtime, const std::string& platform, const std::string& abi) {
    return matches(v.lumino,runtime) && (v.platform.empty() || (v.platform==platform && v.abi==abi));
}
inline std::optional<Variant> select(const std::vector<Variant>& variants, const std::string& requested,
                                    Version runtime, const std::string& platform,const std::string& abi) {
    if(!requested.empty()) version(requested);
    std::optional<Variant> best;
    std::set<Version> seen;
    for(const auto& v:variants) {
        validate(v);
        if(!compatible(v,runtime,platform,abi)) continue;
        if(!requested.empty()&&v.version!=requested) continue;
        auto number=version(v.version);
        if(!seen.insert(number).second) throw std::runtime_error("Ambiguous compatible variants: "+v.version);
        if(!best||number>version(best->version)) best=v;
    }
    return best;
}
}
