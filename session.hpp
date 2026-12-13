#pragma once
#include "bundle.hpp"
#include "release_key.hpp"
namespace bundle {
struct Session {
    fs::path root,pak,sig;
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    void close() noexcept {
        std::error_code ec;
        if(!pak.empty())fs::remove(pak,ec);
        if(!sig.empty())fs::remove(sig,ec);
        if(!root.empty())fs::remove(root,ec);
    }
    ~Session(){close();}
    void open(const fs::path& file,const wchar_t* name){
        auto sealed=read(file);
        auto plain=crypt(releaseKey,sealed,false);
        requireValid(plain.size()>4 && root.empty());
        ULONG n{};
        memcpy(&n,plain.data(),4);
        requireValid(n>0 && n<plain.size()-4);
        // UE4.17 reopens files by path for streamed reads. Never remove the
        // working pair while the mounted archive is being used by the game.
        std::array<unsigned char,16> salt{};
        random(salt.data(),ULONG(salt.size()));
        std::wstring folder=L"AdvancedCustomizationColors-";
        for(auto byte:salt)folder+=std::to_wstring(byte)+L"-";
        auto candidate=fs::temp_directory_path()/folder;
        requireValid(fs::create_directory(candidate));
        root=candidate;pak=root/name;sig=pak;sig.replace_extension(L".sig");
        write(pak,plain.data()+4,n);
        write(sig,plain.data()+4+n,plain.size()-4-n);
    }
};
}
