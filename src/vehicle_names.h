// What a vehicle is called in a sentence and on a panel. The .vehicle files have one name each, as a maker would write it.
#pragma once
#include <cstring>
#include <string>

namespace trmod {
namespace vehicle_names {

// name of the file, in an English sentence after "the" (empty: as it is), in Korean
struct Row { const char* name; const wchar_t* the; const wchar_t* ko; };
constexpr Row kRows[] = {
    {"Merrow 1.1", L"", L"\uba54\ub85c 1.1"},
    {"Merrow Tempo", L"", L"\uba54\ub85c \ud15c\ud3ec"},
    {"Pipit", L"", L"\ud53c\ud54f"},
    {"Ashdown 1.6", L"", L"\uc560\uc2dc\ub2e4\uc6b4 1.6"},
    {"Ashdown Regent", L"", L"\uc560\uc2dc\ub2e4\uc6b4 \ub9ac\uc820\ud2b8"},
    {"Ashdown Estate", L"", L"\uc560\uc2dc\ub2e4\uc6b4 \uc65c\uac74"},
    {"Outing", L"", L"\uc544\uc6b0\ud305"},
    {"Vesper", L"", L"\ubca0\uc2a4\ud37c"},
    {"Dray 500", L"", L"\ub4dc\ub808\uc774 500"},
    {"Kingsmere Cab", L"cab", L"\ud0dd\uc2dc"},
    {"Ashdown Patrol", L"police car", L"\uc21c\ucc30\ucc28"},
    {"Dray 2000", L"", L"\ub4dc\ub808\uc774 2000"},
    {"Ambulance", L"ambulance", L"\uad6c\uae09\ucc28"},
    {"Milk float", L"milk float", L"\uc6b0\uc720 \ubc30\ub2ec\ucc28"},
    {"Haymaker 7.5", L"", L"\ud5e4\uc774\uba54\uc774\ucee4 7.5"},
    {"Haymaker Tipper", L"", L"\ud5e4\uc774\uba54\uc774\ucee4 \ub364\ud504\ud2b8\ub7ed"},
    {"Haymaker Skip", L"", L"\ud5e4\uc774\uba54\uc774\ucee4 \ud3d0\uae30\ubb3c \ud2b8\ub7ed"},
    {"Fire engine", L"fire engine", L"\uc18c\ubc29\ucc28"},
    {"Kingsmere Coachways", L"coach", L"\uad00\uad11\ubc84\uc2a4"},
    {"Community minibus", L"community minibus", L"\ub9c8\uc744 \ubbf8\ub2c8\ubc84\uc2a4"},
    {"Tumble's Ices", L"ice-cream van", L"\uc544\uc774\uc2a4\ud06c\ub9bc \ud2b8\ub7ed"},
    {"Breakdown lorry", L"breakdown lorry", L"\uacac\uc778\ucc28"},
    {"Tractor", L"tractor", L"\ud2b8\ub799\ud130"},
    {"Eldermere Six", L"Eldermere", L"\uc5d8\ub354\ubbf8\uc5b4 \uc2dd\uc2a4"},
    {"Kingsmere bus", L"bus", L"\ubc84\uc2a4"},
    {"Double-decker", L"double-decker", L"\uc774\uce35 \ubc84\uc2a4"},
    {"Westborough Double-Decker Bus", L"double-decker", L"\uc774\uce35 \ubc84\uc2a4"},
    {"Wendover 2000", L"", L"\uc6ec\ub3c4\ubc84 2000"},
    {"Aldwych GT", L"", L"\uc62c\ub4dc\uc704\uce58 GT"},
    {"Moorland 90", L"", L"\ubb34\uc5b4\ub79c\ub4dc 90"},
};
inline std::wstring wide(const char* s) { return std::wstring(s, s + std::strlen(s)); }
inline const Row* row(const char* name) {
    for (const Row& r : kRows) if (!std::strcmp(r.name, name)) return &r;
    return nullptr;
}
// For a heading: "Ashdown Regent".
inline std::wstring title(const char* name, bool ko) {
    const Row* const r = row(name);
    return r && ko ? std::wstring(r->ko) : wide(name);
}
// For a sentence: "the milk float".
inline std::wstring in_sentence(const char* name, bool ko) {
    const Row* const r = row(name);
    if (ko) return r ? std::wstring(r->ko) : wide(name);
    return L"the " + (r && r->the[0] ? std::wstring(r->the) : wide(name));
}

}  // namespace vehicle_names
}  // namespace trmod
