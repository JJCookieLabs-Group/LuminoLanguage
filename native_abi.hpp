#pragma once
#include <boost/version.hpp>
#include <string>
#define LUMINO_STRINGIFY_(v) #v
#define LUMINO_STRINGIFY(v) LUMINO_STRINGIFY_(v)
#ifdef _WIN32
#define LUMINO_EXPORT extern "C" __declspec(dllexport)
#define LUMINO_PLATFORM "windows"
#elif defined(__APPLE__)
#define LUMINO_EXPORT extern "C" __attribute__((visibility("default")))
#define LUMINO_PLATFORM "macos"
#else
#define LUMINO_EXPORT extern "C" __attribute__((visibility("default")))
#define LUMINO_PLATFORM "linux"
#endif
#if defined(__x86_64__) || defined(_M_X64)
#define LUMINO_ARCH "x64"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define LUMINO_ARCH "arm64"
#else
#define LUMINO_ARCH "unsupported"
#endif
// Internal preview ABI: same release, compiler, Boost and libstdc++ ABI required.
#if defined(__APPLE__) && defined(_LIBCPP_VERSION)
inline const char* native_abi(){return "lumino-private-9-clvs-extended-cow-cxx23/" LUMINO_PLATFORM "/" LUMINO_ARCH "/clang-" __clang_version__ "/boost-" LUMINO_STRINGIFY(BOOST_VERSION) "/libcpp-" LUMINO_STRINGIFY(_LIBCPP_VERSION);}
#else
inline const char* native_abi(){return "lumino-private-9-clvs-extended-cow-cxx23/" LUMINO_PLATFORM "/" LUMINO_ARCH "/gcc-" __VERSION__ "/boost-" LUMINO_STRINGIFY(BOOST_VERSION) "/stdcpp-" LUMINO_STRINGIFY(__GLIBCXX__) "/cxx11-" LUMINO_STRINGIFY(_GLIBCXX_USE_CXX11_ABI);}
#endif
inline std::string native_platform(){return LUMINO_PLATFORM "-" LUMINO_ARCH;}

