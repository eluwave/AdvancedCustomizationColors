#include "eye.hpp"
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
    static_assert(std::size(eye::translations)==11);
    for (const auto& t:eye::translations) {
        assert(&eye::resolve(t.language)==&t);
        assert(*(t.*eye::rows[0].label) && *(t.*eye::rows[1].label));
    }
    assert(std::wstring_view(eye::resolve(L"ru_RU").*eye::rows[0].label)==L"Макияж глаз");
    assert(std::wstring_view(eye::resolve(L"ja-JP").*eye::rows[1].label)==L"白目");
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
        assert(attempt(image,dll)==Status::Waiting);
        UnmapViewOfFile(image);CloseHandle(map);CloseHandle(file);
    }
    eye::Entry face[9]{},hair[3]{};
    face[5].category=6; face[5].part=5; face[5].palette=11;
    for (const auto& row:eye::rows) {
        auto* data=row.category?face:hair;
        const int n=row.category?9:3;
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
