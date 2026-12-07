#pragma once
#include <filesystem>
#include <cstdlib>
#include <stdexcept>
namespace lpm_paths {
namespace fs=std::filesystem;
inline fs::path& installation_root(){static fs::path p;return p;}
inline fs::path home(){
 if(auto p=std::getenv("LUMINO_HOME");p&&*p)return fs::absolute(fs::u8path(p));
 if(!installation_root().empty()&&fs::is_directory(installation_root()/"packages"/"int"))return installation_root();
#ifdef _WIN32
 if(auto p=std::getenv("LOCALAPPDATA");p&&*p)return fs::u8path(p)/"Lumino";
#else
 if(auto p=std::getenv("XDG_DATA_HOME");p&&*p)return fs::u8path(p)/"lumino";
 if(auto p=std::getenv("HOME");p&&*p)return fs::u8path(p)/".local"/"share"/"lumino";
#endif
 throw std::runtime_error("Set LUMINO_HOME");
}
inline fs::path external(){return home()/"packages"/"ext";}
}
