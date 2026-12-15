#include "eye.hpp"
#include "nails.hpp"
#include <cassert>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "shared/native.hpp"
#include "mount.hpp"
#include <fstream>
using namespace colorpak;
static bool called=false;
static bool mock(void* platform,const wchar_t* path,unsigned order,const wchar_t* root) {
    assert(platform==&called && order==5 && !root);
    assert(fs::path(path).filename()==filename);
    assert(!std::wcschr(path,L'\\'));
    called=true;
    return true;
}
int wmain(int argc,wchar_t** argv) {
    StartupGate gate{};
    ArchiveList base{&gate,&called,1};
    assert(!gate.ready({},200) && !gate.ready(base,250));
    assert(!gate.ready(base,399));
    base.count++;
    assert(!gate.ready(base,400) && !gate.ready(base,549));
    assert(gate.ready(base,550));
    assert(!gate.ready({},551) && !gate.ready(base,800));
    static_assert(std::size(eye::translations)==11);
    for (const auto& t:eye::translations) {
        assert(&eye::resolve(t.language)==&t);
        for (auto& row:eye::rows) assert(t.*row.label && *(t.*row.label));
    }
    assert(std::wstring_view(eye::resolve(L"ru_RU").*eye::rows[0].label)==L"Макияж глаз");
    assert(std::wstring_view(eye::resolve(L"ja-JP").*eye::rows[1].label)==L"左目の白目");
    assert(eye::resolve(L"PT-br").language==L"pt");
    assert(eye::resolve(L"zh_TW").language==L"zh-hant");
    assert(eye::resolve(L"zh-Hans-HK").language==L"zh-hans");
    assert(eye::resolve(L"zh-Hant-TW").language==L"zh-hant");
    assert(eye::resolve(L"").language==L"en" && eye::resolve(L"xx").language==L"en");
    auto root=fs::temp_directory_path()/(L"Colors mount test "+std::to_wstring(GetCurrentProcessId()));
    assert(fs::create_directory(root));
    fs::create_directory(root/"Paks");
    auto dll=root/"dlls/main.dll";
    auto pak=root/"Paks"/filename;
    auto sig=pak;
    sig.replace_extension(".sig");
    assert(attach(&called,mock,dll)==Status::Missing);
#ifdef ACC_PROTECTED
    assert(argc>=4);
    auto file=root/"Colors.acc";
    fs::copy_file(argv[1],file);
    fs::path work;
    {
        bundle::Session temp;
        temp.open(file,filename);
        work=temp.root;
        assert(bundle::read(temp.pak)==bundle::read(argv[2]));
        assert(bundle::read(temp.sig)==bundle::read(argv[3]));
    }
    assert(!fs::exists(work));
    assert(attach(&called,mock,dll)==Status::Mounted && called);
    fs::remove(file);fs::remove(root/"Paks");fs::remove(root);
    argc-=3;argv+=3;
#else
    std::ofstream(pak).put('x');
    assert(attach(&called,mock,dll)==Status::Missing && !called);
    std::ofstream(sig).put('x');
    assert(attach(&called,mock,dll)==Status::Mounted && called);
    fs::remove(sig);fs::remove(pak);fs::remove(root/"Paks");fs::remove(root);
#endif
    if(argc>1) {
        using namespace advanced;
        HANDLE file=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        assert(file!=INVALID_HANDLE_VALUE);
        HANDLE map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE,0,0,nullptr);
        assert(map);
        image=static_cast<unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
        assert(image && NativeHooks::supportsExecutable() && matches(image));
        assert(field<std::uint64_t>(image,table+0x60)==0x140000000ULL+0x2b3b2b0);
        constexpr unsigned char bodyCall[]={0xe8,0x1a,0xd3,0x04,0,0x4c,0x8b,0xe0,0x48,0x89};
        assert(!memcmp(image+0x3f9db1,bodyCall,sizeof(bodyCall)));
        for(auto [site,target]:std::array<std::pair<int,int>,5>{{
            {0x3e2a12,0x457e40},{0x3e6869,0x458a30},{0x48e480,0x4592d0},
            {0x3efcf2,0x4592d0},{0x3f1af8,0x4592d0}}}) {
            int delta{};
            memcpy(&delta,image+site+1,4);
            assert(image[site]==0xe8 && site+5+delta==target && (site&7)<=3);
        }
        assert(attempt(image,dll)==Status::Waiting);
        UnmapViewOfFile(image);CloseHandle(map);CloseHandle(file);
    }
    {
        nails::Override makeup[]={{6,6,9,0},{6,12,37,0}};
        nails::Override outfit[]={{8,0,4,0},{7,1,18,0},{6,6,0,0}};
        nails::Item head{1,1,2,0,makeup,2,2}, clothing{1,2,43,10,outfit,2,3};
        int calls=0;
        auto update=[&](std::uint64_t tag){outfit[2].color=tag; clothing.count=3; ++calls;};
        nails::sync(&head,&clothing,update);
        assert(outfit[2].color==37 && calls==1);
        nails::sync(&head,&clothing,update);
        assert(calls==1);
        clothing.count=2; // The inventory reconstructs the body without nail polish.
        nails::sync(&head,&clothing,update);
        assert(calls==2 && outfit[2].color==37 && outfit[1].color==18);
        makeup[1].color=0;
        nails::sync(&head,&clothing,update);
        assert(calls==3 && !outfit[2].color);
        makeup[1].color=42;
        clothing.gender=0;
        nails::sync(&head,&clothing,update);
        clothing.gender=1; head.count=1;
        nails::sync(&head,&clothing,update);
        head.count=3;
        nails::sync(&head,&clothing,update);
        assert(calls==3);
    }
    eye::Entry face[12]{},body[7]{};
    face[5].category=6; face[5].part=5; face[5].palette=11;
    for (const auto& row:eye::rows) {
        auto* data=row.uid==eye::nailId?body:face;
        const int n=data==face?12:7;
        assert(row.part<n);
        auto& e=data[row.part];
        e.category=row.category; e.part=row.part; e.palette=100+row.part;
        eye::Entries list{data,n,n};
        const auto result=eye::select(&list,e.palette,row);
        assert(result.data==&e && result.count==1 && face[5].palette==11);
        assert(!eye::select(&list,11,row).count);
        list.count=row.part;
        assert(!eye::select(&list,e.palette,row).count);
        assert(!eye::select(nullptr,e.palette,row).count);
    }
}
