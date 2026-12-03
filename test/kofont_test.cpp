// Offline test for kofont.cpp: a fake game image with a synthetic copy of the JA glyph table, and ko_glyphs.bin files
// written to a temp folder.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "../src/common.h"
#include "../src/game_tr1.h"

namespace trmod {
uint8_t* g_base = nullptr;
static int g_enabled = 1;
static wchar_t g_dir[MAX_PATH];
void log(const char* fmt, ...) { va_list ap; va_start(ap, fmt); printf("      [log] "); vprintf(fmt, ap); printf("\n"); va_end(ap); }
int cfg_int(const wchar_t*, const wchar_t* key, int def) { return wcscmp(key, L"enabled") == 0 ? g_enabled : def; }
void cfg_str(const wchar_t*, const wchar_t*, const wchar_t* def, wchar_t* out, int n) { wcscpy_s(out, n, def); }
const wchar_t* module_dir() { return g_dir; }
}  // namespace trmod

using namespace trmod;

struct Rec { uint32_t cp, meta, glyph, zero; };
static int g_fail = 0;
static void check(bool ok, const char* what) { printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++g_fail; }

static Rec* table() { return reinterpret_cast<Rec*>(g_base + tr1::RVA_GLYPH_TABLE_JA); }

// the shipped layout in the places the check looks at, ascending code points everywhere
static void fill_table() {
    Rec* t = table();
    for (uint32_t i = 0; i < tr1::GLYPH_TABLE_RECORDS; ++i) t[i] = {0x4E00 + i, 0x1000C, i, 0};
    t[0] = {0x2026, 0x1000C, 0, 0};
    t[1] = {0x3000, 0x1000C, 1, 0};
    for (uint32_t i = 2; i <= 6; ++i) t[i] = {0x3001 + i, 0x1000C, i, 0};
    t[7] = {0x300E, 0x1000C, 1184, 0};
    t[8] = {0x300F, 0x1000C, 1185, 0};
    t[9] = {0x3041, 0x1000C, 7, 0};
    t[tr1::GLYPH_TABLE_RECORDS - 1] = {0xFF5E, 0x1000C, 1183, 0};
}
static bool unchanged() {
    Rec fresh[tr1::GLYPH_TABLE_RECORDS];
    Rec* keep = table();
    memcpy(fresh, keep, sizeof(fresh));
    fill_table();
    const bool same = memcmp(fresh, table(), sizeof(fresh)) == 0;
    memcpy(table(), fresh, sizeof(fresh));
    return same;
}
static void write_bin(const char* magic, uint32_t version, const uint32_t* cps, uint32_t n) {
    wchar_t p[MAX_PATH];
    swprintf_s(p, L"%s\\ko_glyphs.bin", g_dir);
    FILE* f = nullptr;
    _wfopen_s(&f, p, L"wb");
    fwrite(magic, 1, 4, f); fwrite(&version, 4, 1, f); fwrite(&n, 4, 1, f); fwrite(cps, 4, n, f);
    fclose(f);
}
static void remove_bin() { wchar_t p[MAX_PATH]; swprintf_s(p, L"%s\\ko_glyphs.bin", g_dir); DeleteFileW(p); }

int main() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x430000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    GetTempPathW(MAX_PATH, g_dir);
    wcscat_s(g_dir, L"kofont_test");
    CreateDirectoryW(g_dir, nullptr);
    remove_bin();

    printf("1. nothing happens without a glyph file\n");
    fill_table();
    check(!kofont_mod.init(), "init returns false (never a menu mod)");
    check(unchanged(), "table untouched when ko_glyphs.bin is missing");

    printf("2. a valid file rewrites the table\n");
    const uint32_t cps[3] = {0xAC00, 0xB098, 0xB2E4};   // ga na da
    write_bin("KOGL", 1, cps, 3);
    fill_table();
    check(!kofont_mod.init(), "init still returns false");
    Rec* t = table();
    check(t[0].cp == 0xAC00 && t[1].cp == 0xB098 && t[2].cp == 0xB2E4, "the syllables take the first records in code point order");
    check(t[0].glyph == 0 && t[1].glyph == 1 && t[2].glyph == 2, "record i uses glyph cell i");
    check(t[3].cp == 0xE000 && t[tr1::GLYPH_TABLE_RECORDS - 1].cp == 0xE000 + tr1::GLYPH_TABLE_RECORDS - 4, "the rest are ascending private-use fillers");
    bool ok = true;
    for (uint32_t i = 0; i < tr1::GLYPH_TABLE_RECORDS; ++i) {
        ok = ok && t[i].meta == 0x1000C && t[i].zero == 0 && t[i].glyph == i && (i == 0 || t[i].cp > t[i - 1].cp);
    }
    check(ok, "all 1233 records: meta 0x1000C, zero field 0, glyph = index, code points strictly ascending");

    printf("3. refusals leave the table alone\n");
    write_bin("KOGL", 1, cps, 3);
    fill_table();
    table()[7].glyph = 5;                                  // another build's table
    Rec other[tr1::GLYPH_TABLE_RECORDS]; memcpy(other, table(), sizeof(other));
    kofont_mod.init();
    check(memcmp(other, table(), sizeof(other)) == 0, "table that is not the known one: untouched");
    write_bin("XXXX", 1, cps, 3);
    fill_table();
    kofont_mod.init();
    check(unchanged(), "wrong magic: untouched");
    write_bin("KOGL", 2, cps, 3);
    fill_table();
    kofont_mod.init();
    check(unchanged(), "unknown version: untouched");
    const uint32_t unsorted[3] = {0xB098, 0xAC00, 0xB2E4};
    write_bin("KOGL", 1, unsorted, 3);
    fill_table();
    kofont_mod.init();
    check(unchanged(), "code points not ascending: untouched");
    const uint32_t ascii[2] = {0x41, 0xAC00};
    write_bin("KOGL", 1, ascii, 2);
    fill_table();
    kofont_mod.init();
    check(unchanged(), "ASCII code point in the list: untouched");
    write_bin("KOGL", 1, cps, 3);
    g_enabled = 0;
    fill_table();
    kofont_mod.init();
    check(unchanged(), "[korean] enabled=0 in trmod.ini: untouched");
    g_enabled = 1;

    printf("4. the largest list fits exactly\n");
    static uint32_t full[tr1::GLYPH_TABLE_RECORDS];
    for (uint32_t i = 0; i < tr1::GLYPH_TABLE_RECORDS; ++i) full[i] = 0xAC00 + i;
    write_bin("KOGL", 1, full, tr1::GLYPH_TABLE_RECORDS);
    fill_table();
    kofont_mod.init();
    check(table()[tr1::GLYPH_TABLE_RECORDS - 1].cp == 0xAC00 + tr1::GLYPH_TABLE_RECORDS - 1 && table()[tr1::GLYPH_TABLE_RECORDS - 1].glyph == tr1::GLYPH_TABLE_RECORDS - 1, "1233 syllables: no fillers, last record = last syllable");
    static uint32_t toomany[tr1::GLYPH_TABLE_RECORDS + 1];
    for (uint32_t i = 0; i <= tr1::GLYPH_TABLE_RECORDS; ++i) toomany[i] = 0xAC00 + i;
    write_bin("KOGL", 1, toomany, tr1::GLYPH_TABLE_RECORDS + 1);
    fill_table();
    kofont_mod.init();
    check(unchanged(), "1234 syllables do not fit: untouched");

    remove_bin();
    printf(g_fail ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
