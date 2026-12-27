#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <vector>
#endif
namespace lpm_paths {
namespace fs=std::filesystem;
inline fs::path from_utf8(std::string_view bytes){
    std::u8string u(bytes.size(),u8'\0');
    if(!bytes.empty())std::memcpy(u.data(),bytes.data(),bytes.size());
    return fs::path(u);
}
// C++20+ returns char8_t from u8string. Keep the existing UTF-8 byte API.
inline std::string utf8(const fs::path& p){auto s=p.u8string();return std::string(s.begin(),s.end());}
inline std::string generic_utf8(const fs::path& p){auto s=p.generic_u8string();return std::string(s.begin(),s.end());}
#ifdef __APPLE__
inline fs::path mac_executable_dir(){
 uint32_t size=1024;std::vector<char> buf(size);
 if(_NSGetExecutablePath(buf.data(),&size)!=0){buf.resize(size);if(_NSGetExecutablePath(buf.data(),&size)!=0)throw std::runtime_error("Cannot locate executable");}
 std::error_code ec;auto resolved=fs::canonical(fs::path(buf.data()),ec);return (ec?fs::absolute(fs::path(buf.data())):resolved).parent_path();
}
#endif
inline fs::path& installation_root(){static fs::path p;return p;}
inline fs::path home(){
 if(auto p=std::getenv("LUMINO_HOME");p&&*p)return fs::absolute(lpm_paths::from_utf8(p));
 if(!installation_root().empty()&&fs::is_directory(installation_root()/"packages"/"int"))return installation_root();
#ifdef _WIN32
 if(auto p=std::getenv("LOCALAPPDATA");p&&*p)return lpm_paths::from_utf8(p)/"Lumino";
#elif defined(__APPLE__)
 if(auto p=std::getenv("HOME");p&&*p)return lpm_paths::from_utf8(p)/"Library"/"Application Support"/"Lumino";
#else
 if(auto p=std::getenv("XDG_DATA_HOME");p&&*p)return lpm_paths::from_utf8(p)/"lumino";
 if(auto p=std::getenv("HOME");p&&*p)return lpm_paths::from_utf8(p)/".local"/"share"/"lumino";
#endif
 throw std::runtime_error("Set LUMINO_HOME");
}
inline fs::path external(){return home()/"packages"/"ext";}
}
