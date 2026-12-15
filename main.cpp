#include <cwchar>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "shared/native.hpp"
#include "eye.hpp"
#include "nails.hpp"
#include <Mod/CppUserModBase.hpp>
#include <DynamicOutput/DynamicOutput.hpp>

#include "mount.hpp"
#include <chrono>
#include <thread>
#include <UE4SSRuntime.hpp>
#include <Unreal/Hooks/Hooks.hpp>
#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UObject.hpp>
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace eye {
    using namespace RC;
    using namespace RC::Unreal;
    using colorpak::Status;
    static Status status=Status::Waiting;
    static void mountPack(const colorpak::ArchiveList* expected=nullptr) {
        if(status!=Status::Waiting) return;
        try {
            std::wstring path(32768,L'\0');
            auto n=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),path.data(),DWORD(path.size()));
            if (!n || n>=path.size()) {status=Status::Missing;return;}
            path.resize(n);
            status=colorpak::attempt(advanced::image,path,expected);
        } catch (...) {status=Status::Rejected;}
    }
    static void reportMount() {
        if(status==Status::Mounted)
            Output::send<LogLevel::Normal>(STR("[AdvancedCustomizationColors] Mounted private PAK (base priority 5).\n"));
        else if(status!=Status::Waiting)
            Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Mount failed: {}.\n"),
                status==Status::Missing?L"asset bundle missing":status==Status::Incompatible?L"unexpected UE4 pak platform":L"archive rejected");
    }
    // A successful mount cannot replace a UObject already cached by Unreal.
    static bool checkPalette() {
        auto* asset=UObjectGlobals::StaticFindObject<UObject*>(nullptr,nullptr,
            STR("/Game/Product/Asset/MeshVisualCustomize/MeshVisualCustomizeData.MeshVisualCustomizeData"));
        if(!asset || asset->HasAnyFlags(static_cast<EObjectFlags>(RF_NeedLoad|RF_NeedPostLoad|
            RF_NeedPostLoadSubobjects|RF_BeginDestroyed|RF_FinishDestroyed)) ||
            asset->HasAnyInternalFlags(EInternalObjectFlags::AsyncLoading)) return false;
        auto* palettes=static_cast<FScriptArray*>(asset->GetValuePtrByPropertyNameInChain(STR("color_palettes")));
        const int count=palettes ? palettes->Num() : -1;
        const bool marker=advanced::gameName("Nails00",0)!=0;
        if(count==25 && marker)
            Output::send<LogLevel::Normal>(STR("[AdvancedCustomizationColors] Active palette verified: 25 palettes with expanded colors.\n"));
        else Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Unexpected palette: count={}, Nails00 name={}; expected 25 and true.\n"),count,marker);
        return true;
    }
    using namespace advanced;
    struct Text { const wchar_t* data; int count,capacity; };
    const Row* identify(void* item) {
        if (!item || field<std::uint8_t>(item,0x20)!=5) return nullptr;
        const auto uid=field<std::uint64_t>(item,0);
        if (uid) for (const auto& row:rows)
            if (uid==gameName(row.uid,0)) return &row;
        return nullptr;
    }
    // Called on the game thread only for the two added rows. Query again
    // when the page is rebuilt so language changes need no mod reload.
    const Labels& currentLabels() {
        static UObject* library{};
        if (!library) library=UObjectGlobals::StaticFindObject<UObject*>(nullptr,nullptr,
            STR("/Script/Engine.Default__KismetInternationalizationLibrary"));
        if (!library) return translations[0];
        auto* fn=library->GetFunctionByNameInChain(STR("GetCurrentLanguage"));
        if (!fn) fn=library->GetFunctionByNameInChain(STR("GetCurrentCulture"));
        if (!fn) return translations[0];
        struct { wchar_t* data; int count,capacity; } value{};
        library->ProcessEvent(fn,&value);
        const auto& labels=value.data && value.count>1 && value.count<=value.capacity && value.count<=64
            ? resolve({value.data,size_t(value.count-1)}) : translations[0];
        // Release the returned FString with the Steam 1.9.0 game allocator.
        if (value.data) native<void (*)(void*)>(0xfa44c0)(value.data);
        return labels;
    }
    void* label(const void* symbol,void* out,void* row) {
        const auto* spec=identify(row);
        if (!spec)
            return native<void* (*)(const void*,void*)>(0x576e20)(symbol,out);
        const auto* localized=currentLabels().*(spec->label);
        const auto n=int(std::wcslen(localized))+1;
        const Text text{localized,n,n};
        return native<void* (*)(void*,const Text*)>(0x2108490)(out,&text);
    }
    using SetColor=void (*)(void*,const nails::Item*,std::uint8_t,int,std::uint64_t,int);
    static const nails::Item* avatarItem(void* avatar,std::uint8_t slot) {
        return native<const nails::Item* (*)(void*,std::uint8_t)>(0x4470d0)(avatar,slot);
    }
    // Both Enter and the Backspace rollback use this editor setter. Write
    // to the editable copy only, so cancelling customization still works.
    static void editColor(void* avatar,const nails::Item* item,std::uint8_t category,
                          int part,std::uint64_t color,int subIndex) {
        const auto set=native<SetColor>(0x457e40);
        set(avatar,item,category,part,color,subIndex);
        if(category!=6 || part!=nails::bodyPart || !nails::supported(item)) return;
        const auto* face=avatarItem(avatar,1);
        if(face && face->category==1)
            set(avatar,face,6,nails::memoryPart,color,0);
    }
    static void syncNails(void* avatar) {
        if(!avatar) return;
        const auto* body=avatarItem(avatar,2);
        nails::sync(avatarItem(avatar,1),body,[&](std::uint64_t color) {
            native<SetColor>(0x457e40)(avatar,body,6,nails::bodyPart,color,0);
        });
    }
    static void equipBody(void* avatar,const nails::Item* equipped,std::uint8_t slot) {
        native<void (*)(void*,const nails::Item*,std::uint8_t)>(0x458a30)(avatar,equipped,slot);
        if(slot==2) syncNails(avatar);
    }
    static void showAppearance(void* component,void* avatar) {
        syncNails(avatar);
        native<void (*)(void*,void*)>(0x4592d0)(component,avatar);
    }
    // The color editor normally routes Makeup to the face. The per-row
    // binding holds the item category used for preview and confirmation.
    void* colorItem(void* avatar, std::uint8_t item, void* binding) {
        const auto uid=field<std::uint64_t>(binding,0);
        if(item==1 && uid && uid==gameName(nailId,0)) {
            syncNails(avatar);
            item=2; // Body
            field<std::uint8_t>(binding,8)=item;
        }
        return native<void* (*)(void*,std::uint8_t)>(0x4470d0)(avatar,item);
    }
    const Entries* lookup(void* part,void*,void* row) {
        const auto* all=native<const Entries* (*)(void*)>(0x4cb3f0)(part);
        const auto* spec=identify(row);
        if (!spec) return all;
        thread_local Entries view{};
        view=select(all,gameName(spec->palette,0),*spec);
        field<bool>(row,0x49)=!view.count;
        return &view;
    }
    class Mod final:public RC::CppUserModBase {
        NativeHooks hooks;
        Hook::GlobalCallbackId check{};
        std::chrono::steady_clock::time_point next{};
        unsigned tries{};
        std::jthread startup;
        ULONGLONG earlyMs{};
        void stopStartup() {
            if(startup.joinable()) {startup.request_stop(); startup.join();}
        }
    public:
        Mod() {
            ModName=STR("AdvancedCustomizationColors");
            ModVersion=STR("3.1.0");
            ModAuthors=STR("eluwave");
            ModDescription=STR("Expanded color palettes, live previews and NPC hair and face colors.");
        }
        void on_cpp_mods_loaded() override {
            if(startup.joinable() || status!=Status::Waiting) return;
            image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
            if(!NativeHooks::supportsExecutable()) return;
            // UE4SS scans can outlast the game's first palette load. Only
            // use the native file platform here, never reflection or hooks.
            try {
                startup=std::jthread([this](std::stop_token stop) {
                    const auto begin=GetTickCount64();
                    colorpak::StartupGate gate{};
                    while(!stop.stop_requested() && GetTickCount64()-begin<30000) {
                        colorpak::ArchiveList list{};
                        colorpak::probe(image,list);
                        if(gate.ready(list,GetTickCount64()) && !stop.stop_requested()) {
                            mountPack(&list);
                            if(status!=Status::Waiting) {
                                earlyMs=GetTickCount64()-begin;
                                return;
                            }
                        }
                        Sleep(15);
                    }
                });
            } catch(...) { /* Normal initialization remains available. */ }
        }
        void on_unreal_init() override {
            // Hand off ownership of status and the session before retrying.
            stopStartup();
            Output::send<LogLevel::Normal>(STR("[AdvancedCustomizationColors] 3.1.0 early mount: {}, elapsed={} ms.\n"),
                status==Status::Mounted ? L"mounted" : status==Status::Waiting ? L"deferred" : L"failed",earlyMs);
            image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
            if(!NativeHooks::supportsExecutable()) {
                Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Unsupported executable; not mounting.\n"));
                return;
            }
            mountPack();
            reportMount();
            if(status!=Status::Waiting && status!=Status::Mounted) return;
            if(UE4SSRuntime::IsEngineTickAvailable()) {
                check=Hook::RegisterEngineTickPreCallback(
                    [this](Hook::TCallbackIterationData<void>& info,UEngine*,float,bool) {
                        auto now=std::chrono::steady_clock::now();
                        if(now<next) return;
                        next=now+std::chrono::milliseconds(250);
                        if(status==Status::Waiting) {mountPack(); reportMount();}
                        try {
                            if(status==Status::Mounted && checkPalette()) {info.RemoveSelf();return;}
                        } catch(...) {info.RemoveSelf();return;}
                        if(++tries>=240 || (status!=Status::Mounted && status!=Status::Waiting)) {
                            Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Startup verification incomplete.\n"));
                            info.RemoveSelf();
                        }
                    },{false,false,STR("AdvancedCustomizationColors"),STR("VerifyMount")});
            } else if(status==Status::Waiting) {
                Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Pak platform not ready; EngineTick unavailable.\n"));
                return;
            }
            // Color rows, appearance editing, equipped outfit, world and preview.
            const Site sites[]={
                {0x3f9d38,{0xe8,0xe3,0xd0,0x17,0},{0x48,0x8b,0xd0,0x48,0x8d},
                    {0x49,0x89,0xf8},reinterpret_cast<std::uintptr_t>(&label)},
                {0x3f9db1,{0xe8,0x1a,0xd3,0x04,0},{0x4c,0x8b,0xe0,0x48,0x89},
                    {0x4d,0x89,0xe8},reinterpret_cast<std::uintptr_t>(&colorItem)},
                {0x3f9e82,{0xe8,0x69,0x15,0x0d,0},{0x48,0x8b,0xd0,0x48,0x8d},
                    {0x49,0x89,0xf8},reinterpret_cast<std::uintptr_t>(&lookup)},
                {0x3e2a12,{0xe8,0x29,0x54,0x07,0},{0x48,0x8b,0xac,0x24,0xa0},
                    {0x90,0x90,0x90},reinterpret_cast<std::uintptr_t>(&editColor)},
                {0x3e6869,{0xe8,0xc2,0x21,0x07,0},{0x45,0x84,0xe4,0x0f,0x85},
                    {0x90,0x90,0x90},reinterpret_cast<std::uintptr_t>(&equipBody)},
                {0x48e480,{0xe8,0x4b,0xae,0xfc,0xff},{0x49,0x8b,0xce,0xe8,0x93},
                    {0x90,0x90,0x90},reinterpret_cast<std::uintptr_t>(&showAppearance)},
                {0x3efcf2,{0xe8,0xd9,0x95,0x06,0},{0x48,0x8b,0xcb,0xe8,0x21},
                    {0x90,0x90,0x90},reinterpret_cast<std::uintptr_t>(&showAppearance)},
                {0x3f1af8,{0xe8,0xd3,0x77,0x06,0},{0x0f,0xb6,0x87,0x84,0},
                    {0x90,0x90,0x90},reinterpret_cast<std::uintptr_t>(&showAppearance)}
            };
            if (!hooks.install(sites))
                RC::Output::send<RC::LogLevel::Warning>(STR("[EyeMakeup] Unsupported or conflicting color editor. Row disabled.\n"));
            else RC::Output::send<RC::LogLevel::Normal>(STR("[EyeMakeup] Color row extension loaded.\n"));
        }
        ~Mod() override {stopStartup(); if(check) Hook::UnregisterCallback(check); hooks.remove();}
    };
}
extern "C" __declspec(dllexport) RC::CppUserModBase* start_mod(){return new eye::Mod;}
extern "C" __declspec(dllexport) void uninstall_mod(RC::CppUserModBase* mod){delete mod;}
