#pragma once
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <sstream>
#include <iomanip>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#if defined(LUMINO_LAZY_CRYPTO) && defined(__linux__)
#include <dlfcn.h>
#include <openssl/opensslv.h>
#define LUMINO_CRYPTO_STRINGIFY_IMPL(x) #x
#define LUMINO_CRYPTO_STRINGIFY(x) LUMINO_CRYPTO_STRINGIFY_IMPL(x)
#endif
#endif
namespace native_integrity {
using namespace std;
#if defined(_WIN32) && defined(LUMINO_RUNTIME_ONLY)
// Crypto remains provided by Windows. Load the system DLL only if used.
inline HMODULE bcrypt_library(){
    static HMODULE lib=LoadLibraryExW(L"bcrypt.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)throw runtime_error("Windows cryptographic provider unavailable");
    return lib;
}
template<class T> inline T bcrypt_symbol(const char* name){
    auto fn=reinterpret_cast<T>(GetProcAddress(bcrypt_library(),name));
    if(!fn)throw runtime_error("Windows cryptographic provider symbol unavailable");
    return fn;
}
#endif
#if defined(LUMINO_LAZY_CRYPTO) && defined(__linux__)
struct CryptoDigest {
    void* lib=nullptr;
    decltype(&EVP_Digest) digest=nullptr;
    decltype(&EVP_sha256) sha256=nullptr;
    CryptoDigest(){
#if defined(OPENSSL_VERSION_MAJOR) && OPENSSL_VERSION_MAJOR >= 3
        lib=dlopen("libcrypto.so." LUMINO_CRYPTO_STRINGIFY(OPENSSL_VERSION_MAJOR),RTLD_NOW|RTLD_LOCAL);
#else
        lib=dlopen("libcrypto.so.1.1",RTLD_NOW|RTLD_LOCAL);
#endif
        if(!lib)throw runtime_error("SHA-256 unavailable: libcrypto");
        digest=reinterpret_cast<decltype(digest)>(dlsym(lib,"EVP_Digest"));
        sha256=reinterpret_cast<decltype(sha256)>(dlsym(lib,"EVP_sha256"));
        if(!digest||!sha256){dlclose(lib);throw runtime_error("SHA-256 unavailable: OpenSSL symbols");}
    }
    ~CryptoDigest(){if(lib)dlclose(lib);}
    CryptoDigest(const CryptoDigest&)=delete;
};
inline CryptoDigest& crypto_digest(){static CryptoDigest api;return api;}
#endif
inline std::string hash256(const std::string&s){array<unsigned char,32>b{};
#ifdef _WIN32
#if defined(LUMINO_RUNTIME_ONLY)
 static auto open=bcrypt_symbol<decltype(&BCryptOpenAlgorithmProvider)>("BCryptOpenAlgorithmProvider");
 static auto hash=bcrypt_symbol<decltype(&BCryptHash)>("BCryptHash");
 static auto close=bcrypt_symbol<decltype(&BCryptCloseAlgorithmProvider)>("BCryptCloseAlgorithmProvider");
#else
 auto open=&BCryptOpenAlgorithmProvider;
 auto hash=&BCryptHash;auto close=&BCryptCloseAlgorithmProvider;
#endif
 BCRYPT_ALG_HANDLE h=nullptr;if(open(&h,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("SHA-256 unavailable");auto st=hash(h,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())),ULONG(s.size()),b.data(),ULONG(b.size()));close(h,0);if(st<0)throw std::runtime_error("SHA-256 failed");
#elif defined(LUMINO_LAZY_CRYPTO) && defined(__linux__)
 auto& api=crypto_digest();unsigned int n=0;
 if(!api.digest(s.data(),s.size(),b.data(),&n,api.sha256(),nullptr)||n!=32)throw std::runtime_error("SHA-256 failed");
#else
 unsigned int n=0;if(!EVP_Digest(s.data(),s.size(),b.data(),&n,EVP_sha256(),nullptr)||n!=32)throw std::runtime_error("SHA-256 failed");
#endif
 ostringstream o;for(auto v:b)o<<hex<<setw(2)<<setfill('0')<<int(v);return o.str();}
inline std::string read_binary(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("cannot read native file");std::string r;char b[8192];while(f){f.read(b,sizeof b);r.append(b,static_cast<size_t>(f.gcount()));if(r.size()>8*1024*1024)throw std::runtime_error("native file too large");}if(f.bad())throw std::runtime_error("native read failed");return r;}
}

