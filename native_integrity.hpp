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
#endif
namespace native_integrity {
using namespace std;
inline std::string hash256(const std::string&s){array<unsigned char,32>b{};
#ifdef _WIN32
 BCRYPT_ALG_HANDLE h=nullptr;if(BCryptOpenAlgorithmProvider(&h,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("SHA-256 unavailable");auto st=BCryptHash(h,nullptr,0,reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())),ULONG(s.size()),b.data(),ULONG(b.size()));BCryptCloseAlgorithmProvider(h,0);if(st<0)throw std::runtime_error("SHA-256 failed");
#else
 unsigned int n=0;if(!EVP_Digest(s.data(),s.size(),b.data(),&n,EVP_sha256(),nullptr)||n!=32)throw std::runtime_error("SHA-256 failed");
#endif
 ostringstream o;for(auto v:b)o<<hex<<setw(2)<<setfill('0')<<int(v);return o.str();}
inline std::string read_binary(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("cannot read native file");std::string r;char b[8192];while(f){f.read(b,sizeof b);r.append(b,static_cast<size_t>(f.gcount()));if(r.size()>8*1024*1024)throw std::runtime_error("native file too large");}if(f.bad())throw std::runtime_error("native read failed");return r;}
}
