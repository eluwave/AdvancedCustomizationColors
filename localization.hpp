#pragma once
#include <string_view>

namespace eye {
    struct Labels {
        std::wstring_view language;
        const wchar_t* makeup;
        const wchar_t* whites;
        const wchar_t* rightWhites;
        const wchar_t* leftIris;
        const wchar_t* rightIris;
        const wchar_t* lashes;
        const wchar_t* nails;
    };
    inline constexpr Labels translations[] = {
        {L"en", L"Eye Makeup", L"Left Eye White", L"Right Eye White", L"Left Iris Accent", L"Right Iris Accent", L"Eyelashes", L"Fingernails"},
        {L"fr", L"Maquillage des yeux", L"Blanc de l’œil gauche", L"Blanc de l’œil droit", L"Nuance iris gauche", L"Nuance iris droit", L"Cils", L"Ongles"},
        {L"de", L"Augen-Make-up", L"Augenweiß links", L"Augenweiß rechts", L"Irisakzent links", L"Irisakzent rechts", L"Wimpern", L"Fingernägel"},
        {L"it", L"Trucco occhi", L"Bianco occhio sx", L"Bianco occhio dx", L"Sfumatura iride sx", L"Sfumatura iride dx", L"Ciglia", L"Unghie"},
        {L"es", L"Maquillaje de ojos", L"Blanco ojo izq.", L"Blanco ojo der.", L"Tono iris izq.", L"Tono iris der.", L"Pestañas", L"Uñas"},
        {L"pt", L"Maquiagem dos olhos", L"Branco olho esq.", L"Branco olho dir.", L"Tom da íris esq.", L"Tom da íris dir.", L"Cílios", L"Unhas"},
        {L"ru", L"Макияж глаз", L"Белок левого глаза", L"Белок правого глаза", L"Оттенок левой радужки", L"Оттенок правой радужки", L"Ресницы", L"Ногти"},
        {L"ja", L"アイメイク", L"左目の白目", L"右目の白目", L"左目の虹彩（副色）", L"右目の虹彩（副色）", L"まつ毛", L"爪"},
        {L"ko", L"눈 화장", L"왼쪽 흰자위", L"오른쪽 흰자위", L"왼쪽 홍채 보조색", L"오른쪽 홍채 보조색", L"속눈썹", L"손톱"},
        {L"zh-hans", L"眼妆", L"左眼眼白", L"右眼眼白", L"左眼虹膜辅色", L"右眼虹膜辅色", L"睫毛", L"指甲"},
        {L"zh-hant", L"眼妝", L"左眼眼白", L"右眼眼白", L"左眼虹膜輔色", L"右眼虹膜輔色", L"睫毛", L"指甲"},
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
