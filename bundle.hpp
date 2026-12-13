#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <vector>
#include <stdexcept>
#pragma comment(lib,"bcrypt.lib")

namespace bundle {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
using Key=std::array<unsigned char,32>;
constexpr size_t limit=64*1024*1024;
inline void requireValid(bool ok){if(!ok) throw std::runtime_error("Invalid customization asset bundle");}
inline Bytes read(const fs::path& path) {
    auto n=fs::file_size(path);
    requireValid(n && n<=limit);
    Bytes bytes(n);
    std::ifstream f(path,std::ios::binary);
    requireValid(bool(f.read(reinterpret_cast<char*>(bytes.data()),n)));
    return bytes;
}
inline void random(unsigned char* p,ULONG n) {
    requireValid(BCryptGenRandom(nullptr,p,n,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0);
}
struct Cipher {
    BCRYPT_ALG_HANDLE alg{};
    BCRYPT_KEY_HANDLE key{};
    ~Cipher(){if(key)BCryptDestroyKey(key);if(alg)BCryptCloseAlgorithmProvider(alg,0);}
    void init(Key& secret) {
        requireValid(!BCryptOpenAlgorithmProvider(&alg,BCRYPT_AES_ALGORITHM,nullptr,0));
        requireValid(!BCryptSetProperty(alg,BCRYPT_CHAINING_MODE,(PUCHAR)BCRYPT_CHAIN_MODE_GCM,sizeof(BCRYPT_CHAIN_MODE_GCM),0));
        requireValid(!BCryptGenerateSymmetricKey(alg,&key,nullptr,0,secret.data(),ULONG(secret.size()),0));
    }
};
// Envelope: version, random 96-bit nonce, 128-bit tag, authenticated ciphertext.
// Plaintext: uint32 pak length (little endian), pak bytes, matching sig bytes.
inline Bytes crypt(Key secret,Bytes& input,bool seal) {
    constexpr ULONG header=32;
    requireValid(input.size()<=limit-header && (seal || input.size()>header));
    ULONG n=ULONG(input.size())-(seal?0:header);
    Bytes out(n+(seal?header:0));
    auto* h=seal?out.data():input.data();
    if(seal){memcpy(h,"ACC1",4);random(h+4,12);}
    requireValid(!memcmp(h,"ACC1",4));
    Cipher c;
    c.init(secret);
    SecureZeroMemory(secret.data(),secret.size());
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce=h+4;info.cbNonce=12;
    info.pbTag=h+16;info.cbTag=16;
    info.pbAuthData=h;info.cbAuthData=4;
    ULONG done{};
    auto result=seal?BCryptEncrypt(c.key,input.data(),n,&info,nullptr,0,out.data()+header,n,&done,0):
                     BCryptDecrypt(c.key,input.data()+header,n,&info,nullptr,0,out.data(),n,&done,0);
    requireValid(result==0 && done==n);
    return out;
}
inline void write(const fs::path& path,const unsigned char* data,size_t n) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data),n);
    out.close();
    requireValid(bool(out));
}
}
