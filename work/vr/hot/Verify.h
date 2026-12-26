#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <filesystem>
#include <string>
#include "keys/PublicKey.h"
#pragma comment(lib,"bcrypt.lib")

namespace deskhot {
namespace detail {
struct SignatureRead {
    HANDLE file;
    explicit SignatureRead(const std::filesystem::path& path) noexcept :
        file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)) {}
    SignatureRead(const SignatureRead&)=delete;
    SignatureRead& operator=(const SignatureRead&)=delete;
    ~SignatureRead(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
};
inline bool regularModuleFile(HANDLE h,LARGE_INTEGER& size) noexcept {
    BY_HANDLE_FILE_INFORMATION info{};
    return h && h!=INVALID_HANDLE_VALUE && GetFileType(h)==FILE_TYPE_DISK
        && GetFileInformationByHandle(h,&info)
        && !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))
        && GetFileSizeEx(h,&size) && size.QuadPart>0;
}

struct SignatureContext {
    BCRYPT_ALG_HANDLE sha{},rsa{};
    BCRYPT_HASH_HANDLE hash{};
    BCRYPT_KEY_HANDLE key{};
    SignatureContext()=default;
    SignatureContext(const SignatureContext&)=delete;
    SignatureContext& operator=(const SignatureContext&)=delete;
    ~SignatureContext(){
        if(key)BCryptDestroyKey(key);
        if(hash)BCryptDestroyHash(hash);
        if(rsa)BCryptCloseAlgorithmProvider(rsa,0);
        if(sha)BCryptCloseAlgorithmProvider(sha,0);
    }
    bool digestFile(HANDLE file,LONGLONG length,BYTE (&digest)[32]) noexcept {
        if(BCryptOpenAlgorithmProvider(&sha,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0 ||
           BCryptCreateHash(sha,&hash,nullptr,0,nullptr,0,0)<0)return false;
        BYTE block[65536];
        while(length>0){
            DWORD count=0;
            const DWORD wanted=length<65536?static_cast<DWORD>(length):65536u;
            if(!ReadFile(file,block,wanted,&count,nullptr)||!count||
               BCryptHashData(hash,block,count,0)<0)return false;
            length-=count;
        }
        return BCryptFinishHash(hash,digest,sizeof(digest),0)>=0;
    }
    bool verifyDigest(BYTE (&digest)[32],BYTE (&signature)[384]) noexcept {
        if(BCryptOpenAlgorithmProvider(&rsa,BCRYPT_RSA_ALGORITHM,nullptr,0)<0 ||
           BCryptImportKeyPair(rsa,nullptr,BCRYPT_RSAPUBLIC_BLOB,&key,
                               const_cast<PUCHAR>(publicBlob),sizeof(publicBlob),0)<0)return false;
        BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
        return BCryptVerifySignature(key,&padding,digest,sizeof(digest),signature,
                                     sizeof(signature),BCRYPT_PAD_PKCS1)>=0;
    }
};
} // namespace detail

// Pass a synchronous read handle opened without FILE_SHARE_WRITE or
// FILE_SHARE_DELETE. Keep it open across verification and LoadLibraryExW.
inline bool authentic(HANDLE lockedDll,const std::filesystem::path& signatureFile,
                      const std::string& lowercaseHash) noexcept {
    if(lowercaseHash.size()!=64 || signatureFile.empty() ||
       signatureFile.native().find(L'\0')!=std::wstring::npos)return false;
    for(unsigned char c:lowercaseHash)
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
    LARGE_INTEGER dllSize{},sigSize{};
    if(!detail::regularModuleFile(lockedDll,dllSize))return false;
    detail::SignatureRead sig(signatureFile);
    BYTE signature[384];
    DWORD count=0;
    if(!detail::regularModuleFile(sig.file,sigSize)||sigSize.QuadPart!=sizeof(signature)||
       !ReadFile(sig.file,signature,sizeof(signature),&count,nullptr)||count!=sizeof(signature))return false;

    LARGE_INTEGER zero{},initial{};
    if(!SetFilePointerEx(lockedDll,zero,&initial,FILE_CURRENT)||
       !SetFilePointerEx(lockedDll,zero,nullptr,FILE_BEGIN))return false;
    BYTE digest[32]{};
    detail::SignatureContext context;
    const bool hashed=context.digestFile(lockedDll,dllSize.QuadPart,digest);
    if(!SetFilePointerEx(lockedDll,initial,nullptr,FILE_BEGIN)||!hashed)return false;
    static constexpr char hex[]="0123456789abcdef";
    for(unsigned i=0;i<sizeof(digest);++i)
        if(lowercaseHash[2*i]!=hex[digest[i]>>4]||lowercaseHash[2*i+1]!=hex[digest[i]&15])return false;
    return context.verifyDigest(digest,signature);
}
} // namespace deskhot
