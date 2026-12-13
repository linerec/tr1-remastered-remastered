// Korean glyph table: lets the game draw Hangul by rewriting its Japanese glyph table at start-up.
//
// The game draws CJK text from glyph atlases (TEX\FONT_JA*.DDS) and finds a character's cell through a table in
// tomb1.dll's .rdata: 1233 records {code point, 0x1000C, glyph index, 0}, sorted by code point (found with REA/Ghidra;
// see game_tr1.h). The tool in ko\ paints Hangul syllables into the first cells of those atlases and writes
// ko_glyphs.bin (the syllables in code point order). Here we replace the table with: record i = syllable i -> glyph i,
// then unused filler records (private-use code points, still ascending) for the remaining glyph slots. Choosing
// "Japanese" in the game's language menu then shows Korean text (TEXT\JA\*.TXT are replaced by the same tool).
//
// Nothing is written unless ko_glyphs.bin sits next to this DLL AND the table is byte-for-byte the shipped one, so
// another game build or a missing file leaves the game alone. The DLL file on disk is never modified.
// It is not a menu mod: init() does its work and returns false so it is not listed or run again.
#include <cstdio>
#include <cstdlib>

#include "common.h"
#include "game_tr1.h"

namespace trmod {
namespace {

struct Rec { uint32_t cp, meta, glyph, zero; };
constexpr uint32_t kMeta = 0x1000C;
constexpr uint32_t kFillerBase = 0xE000;   // private use area: sorts after every Hangul syllable (<= U+D7A3)

bool table_matches(const Rec* t) {
    const uint32_t n = tr1::GLYPH_TABLE_RECORDS;
    if (t[0].cp != 0x2026 || t[0].glyph != 0) return false;
    if (t[1].cp != 0x3000 || t[1].glyph != 1) return false;
    if (t[7].cp != 0x300E || t[7].glyph != 1184) return false;     // the two brackets that were appended at the end
    if (t[9].cp != 0x3041 || t[9].glyph != 7) return false;
    if (t[n - 1].cp != 0xFF5E || t[n - 1].glyph != 1183) return false;
    for (uint32_t i = 0; i < n; ++i) {
        if (t[i].meta != kMeta || t[i].zero != 0) return false;
        if (i > 0 && t[i].cp <= t[i - 1].cp) return false;          // sorted, which the lookup relies on
    }
    return true;
}

// ko_glyphs.bin: "KOGL", u32 version 1, u32 count, count x u32 code points (ascending, Hangul).
bool load_glyphs(uint32_t* cps, uint32_t* count) {
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"%s\\ko_glyphs.bin", module_dir());
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;
    char magic[4];
    uint32_t version = 0, n = 0;
    bool ok = fread(magic, 1, 4, f) == 4 && magic[0] == 'K' && magic[1] == 'O' && magic[2] == 'G' && magic[3] == 'L' &&
              fread(&version, 4, 1, f) == 1 && version == 1 && fread(&n, 4, 1, f) == 1 && n > 0 && n <= tr1::GLYPH_TABLE_RECORDS &&
              fread(cps, 4, n, f) == n;
    fclose(f);
    if (!ok) return false;
    for (uint32_t i = 0; i < n; ++i) {
        if (cps[i] < 0x80 || cps[i] >= kFillerBase) return false;
        if (i > 0 && cps[i] <= cps[i - 1]) return false;
    }
    *count = n;
    return true;
}

bool apply(const uint32_t* cps, uint32_t n) {
    Rec* t = reinterpret_cast<Rec*>(g_base + tr1::RVA_GLYPH_TABLE_JA);
    __try {
        if (!table_matches(t)) return false;
        DWORD old = 0;
        if (!VirtualProtect(t, sizeof(Rec) * tr1::GLYPH_TABLE_RECORDS, PAGE_READWRITE, &old)) return false;
        for (uint32_t i = 0; i < tr1::GLYPH_TABLE_RECORDS; ++i) {
            t[i].cp = i < n ? cps[i] : kFillerBase + (i - n);
            t[i].meta = kMeta;
            t[i].glyph = i;
            t[i].zero = 0;
        }
        VirtualProtect(t, sizeof(Rec) * tr1::GLYPH_TABLE_RECORDS, old, &old);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool g_applied = false;

bool kofont_init() {
    if (!cfg_int(L"korean", L"enabled", 1)) return false;
    static uint32_t cps[tr1::GLYPH_TABLE_RECORDS];
    uint32_t n = 0;
    if (!load_glyphs(cps, &n)) return false;       // no (valid) ko_glyphs.bin: the usual case, say nothing
    g_applied = apply(cps, n);
    if (g_applied) log("korean: glyph table rewritten with %u Hangul syllables (Japanese slot)", n);
    else log("korean: ko_glyphs.bin found but the glyph table is not the known one; left alone");
    return false;
}

}  // namespace

bool kofont_applied() { return g_applied; }

Mod kofont_mod = {"korean", "Korean glyph table (start-up only)", kofont_init, nullptr, nullptr, nullptr, false, false};

}  // namespace trmod
