#pragma once
#include "localization.hpp"
#include <cstdint>
#include <cstddef>
namespace eye {
    struct Entry {
        std::uint8_t category;
        std::int32_t part;
        const void* materials;
        int count,capacity;
        std::uint64_t palette,texture;
    };
    struct Entries { const Entry* data; int count,capacity; };
    static_assert(sizeof(Entry)==40 && offsetof(Entry,palette)==24 && sizeof(Entries)==16);

    struct Row { const char* uid; const char* palette; const wchar_t* Labels::*label; int category,part; };
    inline constexpr char nailId[]="ACC_NailsColor";
    inline constexpr Row rows[]={
        {"ACC_EyeMakeupColor","EyeMakeup00",&Labels::makeup,6,6},
        {"ACC_EyeWhitesColor","EyeWhites00",&Labels::whites,6,7},
        {"ACC_RightWhitesColor","RightWhites00",&Labels::rightWhites,6,8},
        {"ACC_LeftIrisColor","LeftIris00",&Labels::leftIris,6,9},
        {"ACC_RightIrisColor","RightIris00",&Labels::rightIris,6,10},
        {"ACC_LashesColor","Lashes00",&Labels::lashes,6,11},
        {nailId,"Nails00",&Labels::nails,6,6},
    };

    // The game's row builder copies this view immediately. Restrict its search
    // to the added part; never modify the shared mesh or the original cheek.
    inline Entries select(const Entries* all,std::uint64_t palette,const Row& row) {
        if (!all || !all->data || all->count<1 || all->count>all->capacity ||
            all->count>128 || !palette) return {};
        for (int i=0;i<all->count;++i) {
            const auto& e=all->data[i];
            if (e.category==row.category && e.part==row.part && e.palette==palette)
                return {&e,1,1};
        }
        return {};
    }
}
