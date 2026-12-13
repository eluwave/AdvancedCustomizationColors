#pragma once
#include <string_view>

namespace eye {
    struct Labels {
        std::wstring_view language;
        const wchar_t* makeup;
        const wchar_t* whites;
    };
    inline constexpr Labels translations[] = {
        {L"en", L"Eye Makeup", L"Eye Whites"},
        {L"fr", L"Maquillage des yeux", L"Blanc des yeux"},
        {L"de", L"Augen-Make-up", L"Augenweiß"},
        {L"it", L"Trucco occhi", L"Bianco degli occhi"},
        {L"es", L"Maquillaje de ojos", L"Blanco de los ojos"},
        {L"pt", L"Maquiagem dos olhos", L"Branco dos olhos"},
        {L"ru", L"Макияж глаз", L"Белки глаз"},
        {L"ja", L"アイメイク", L"白目"},
        {L"ko", L"눈 화장", L"흰자위"},
        {L"zh-hans", L"眼妆", L"眼白"},
        {L"zh-hant", L"眼妝", L"眼白"},
    };

    inline const Labels& resolve(std::wstring_view tag) {
        wchar_t normalized[64]{};
        if (tag.size() >= 64) return translations[0];
        for (size_t i=0; i<tag.size(); ++i) {
            const auto c=tag[i];
            normalized[i]=c==L'_' ? L'-' : (c>=L'A' && c<=L'Z' ? wchar_t(c+32) : c);
        }
        tag={normalized,tag.size()};
        auto base=tag.substr(0,tag.find(L'-'));
        if (base==L"zh") {
            const auto suffix=tag.substr(2);
            const bool traditional=suffix.starts_with(L"-hant") || suffix==L"-tw" ||
                                   suffix==L"-hk" || suffix==L"-mo";
            base=traditional ? L"zh-hant" : L"zh-hans";
        }
        for (const auto& labels:translations)
            if (labels.language==base) return labels;
        return translations[0];
    }
}
