#include <cwchar>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "shared/native.hpp"
#include "eye.hpp"
#include <Mod/CppUserModBase.hpp>
#include <DynamicOutput/DynamicOutput.hpp>

#include "mount.hpp"
#include <chrono>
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
    static void mountPack() {
        if(status!=Status::Waiting) return;
        try {
            std::wstring path(32768,L'\0');
            auto n=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),path.data(),DWORD(path.size()));
            if (!n || n>=path.size()) {status=Status::Missing;return;}
            path.resize(n);
            status=colorpak::attempt(advanced::image,path);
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
        if(palettes && palettes->Num()==20 && advanced::gameName("EyeWhites00",0))
            Output::send<LogLevel::Normal>(STR("[AdvancedCustomizationColors] Active palette verified: 20 palettes with Eye Whites.\n"));
        else Output::send<LogLevel::Warning>(STR("[AdvancedCustomizationColors] Unexpected palette: asset loaded early or conflicting PAK.\n"));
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
    public:
        Mod() {
            ModName=STR("AdvancedCustomizationColors");
            ModVersion=STR("3.0.2");
            ModAuthors=STR("eluwave");
            ModDescription=STR("Expanded color palettes, live previews and NPC hair and face colors.");
        }
        void on_unreal_init() override {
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
            // Pass the current row (RDI) as the third argument at the two
            // color-page call sites. No global material or save hooks.
            const Site sites[]={
                {0x3f9d38,{0xe8,0xe3,0xd0,0x17,0},{0x48,0x8b,0xd0,0x48,0x8d},
                    {0x49,0x89,0xf8},reinterpret_cast<std::uintptr_t>(&label)},
                {0x3f9e82,{0xe8,0x69,0x15,0x0d,0},{0x48,0x8b,0xd0,0x48,0x8d},
                    {0x49,0x89,0xf8},reinterpret_cast<std::uintptr_t>(&lookup)}
            };
            if (!hooks.install(sites))
                RC::Output::send<RC::LogLevel::Warning>(STR("[EyeMakeup] Unsupported or conflicting color editor. Row disabled.\n"));
            else RC::Output::send<RC::LogLevel::Normal>(STR("[EyeMakeup] Color row extension loaded.\n"));
        }
        ~Mod() override {if(check) Hook::UnregisterCallback(check); hooks.remove();}
    };
}
extern "C" __declspec(dllexport) RC::CppUserModBase* start_mod(){return new eye::Mod;}
extern "C" __declspec(dllexport) void uninstall_mod(RC::CppUserModBase* mod){delete mod;}
