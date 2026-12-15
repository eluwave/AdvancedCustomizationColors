#pragma once
#include <cstdint>
#include <cstddef>

namespace nails {
    // Steam 1.9.0: one avatar item contains an ID and a material override array.
    struct Override {
        std::uint8_t category;
        std::int32_t part;
        std::uint64_t color, texture;
    };
    struct Item {
        std::uint8_t gender, category;
        std::uint32_t type, variant;
        const Override* data;
        int count, capacity;
    };
    static_assert(sizeof(Override)==24 && offsetof(Override,color)==8);
    static_assert(sizeof(Item)==32 && offsetof(Item,data)==16);

    // Part 6 on the body is the render target. Part 12 on the face has
    // no material slots: it carries the choice across equipment rebuilds.
    constexpr int bodyPart=6, memoryPart=12;
    inline const Override* find(const Item* item, int part) {
        if(!item || !item->data || item->count<1 || item->count>item->capacity ||
           item->count>128) return nullptr;
        for(int i=0;i<item->count;++i) {
            const auto& entry=item->data[i];
            if(entry.category==6 && entry.part==part && !entry.texture) return &entry;
        }
        return nullptr;
    }
    inline bool supported(const Item* body) {
        return body && body->category==2 && body->gender==1;
    }
    template<class Write>
    void sync(const Item* face,const Item* body,Write write) {
        if(!supported(body) || !face || face->category!=1) return;
        const auto* saved=find(face,memoryPart);
        if(!saved) return;
        const auto* current=find(body,bodyPart);
        if((current ? current->color : 0)!=saved->color) write(saved->color);
    }
}
