#pragma once
#include <filesystem>
#include <string>
#include <algorithm>
#include <cstdint>
#include <cstring>

#ifdef ACC_PROTECTED
#include "session.hpp"
#endif
namespace colorpak {
    namespace fs=std::filesystem;
    // Steam Fatal Bullet 1.9.0. FPakFileModule::GetPlatformFile stores a
    // TUniquePtr; do not construct a second platform or walk arbitrary files.
    constexpr auto singleton=0x4cb0228, table=0x42bdcc0, mount=0x2b3e820;
    constexpr wchar_t filename[]=L"zAdvancedCustomizationColors_99_P.pak";
    using Mount=bool(*)(void*,const wchar_t*,std::uint32_t,const wchar_t*);
    enum class Status { Waiting, Ready, Incompatible, Missing, Rejected, Mounted };

    inline bool matches(const unsigned char* exe) {
        constexpr unsigned char target[]={0xe9,0x1b,0xd6,0xdf,0x0a};
        constexpr unsigned char body[]={0x48,0x89,0x5c,0x24,0x10,0x44,0x89,0x44,0x24,0x18,0x48,0x89,0x4c,0x24,8};
        constexpr unsigned char getter[]={0x48,0x8b,5,0x2a,0xe3,0x3d,0xf7};
        return !std::memcmp(exe+mount,target,sizeof target) &&
               !std::memcmp(exe+0xd93be40,body,sizeof body) &&
               !std::memcmp(exe+0xd8d1ef7,getter,sizeof getter);
    }
    inline Status attach(void* platform,Mount fn,const fs::path& dll) {
#ifdef ACC_PROTECTED
        auto file=dll.parent_path().parent_path()/L"Colors.acc";
        if(!fs::is_regular_file(file))return Status::Missing;
        static bundle::Session session;
        session.open(file,filename);
        auto path=session.pak.generic_wstring();
#else
        auto pak=dll.parent_path().parent_path()/L"Paks"/filename;
        auto sig=pak;
        sig.replace_extension(L".sig");
        std::error_code ec;
        for (const auto& file:{pak,sig})
            if(!fs::is_regular_file(file,ec) || fs::file_size(file,ec)==0 || ec)
                return Status::Missing;
        auto path=pak.generic_wstring();
#endif
        // Keep the embedded ../../../SAOFB/Content/Product/ mount point.
        // UE adds the _99_P patch bonus itself; 5 outranks normal roots 1-4.
        return fn(platform,path.c_str(),5,nullptr)?Status::Mounted:Status::Rejected;
    }
    struct ArchiveList {
        void* platform{};
        void* data{};
        int count{};
        bool operator==(const ArchiveList&) const = default;
    };
    // Do not enter Mount while the base PAK list is still being populated.
    struct StartupGate {
        ArchiveList last{};
        ULONGLONG since{};
        bool ready(ArchiveList current, ULONGLONG now) {
            if (current!=last) {last=current; since=now;}
            return current.platform && current.data && current.count>0 && now-since>=150;
        }
    };
    inline Status probe(unsigned char* exe, ArchiveList& list) {
        list={};
        if(!matches(exe)) return Status::Incompatible;
        auto platform=advanced::field<void*>(exe,singleton);
        if(!platform) return Status::Waiting;
        MEMORY_BASIC_INFORMATION region{};
        if(!VirtualQuery(platform,&region,sizeof region) || region.State!=MEM_COMMIT ||
           (region.Protect & (PAGE_NOACCESS|PAGE_GUARD)) ||
           reinterpret_cast<uintptr_t>(platform)+0x20>reinterpret_cast<uintptr_t>(region.BaseAddress)+region.RegionSize ||
           advanced::field<void*>(platform,0)!=exe+table) return Status::Incompatible;
        // Wait until the lower platform and base archive list are initialized.
        auto data=advanced::field<void*>(platform,16);
        auto count=advanced::field<int>(platform,24);
        if(!advanced::field<void*>(platform,8) || !data || count<1 ||
           count>advanced::field<int>(platform,28)) return Status::Waiting;
        list={platform,data,count};
        return Status::Ready;
    }
    inline Status attempt(unsigned char* exe,const fs::path& dll,const ArchiveList* expected=nullptr) {
        ArchiveList list{};
        auto result=probe(exe,list);
        if(result!=Status::Ready) return result;
        if(expected && *expected!=list) return Status::Waiting;
        return attach(list.platform,reinterpret_cast<Mount>(exe+mount),dll);
    }
}
