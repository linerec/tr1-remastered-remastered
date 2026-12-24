// Is there anything of the three games in what we ship? Developer side only, reads only.
//
//   scan_games REPORT.txt PACKAGE_DIRECTORY GAME [STOCK_DIRECTORY [ENDINGS]]          ENDINGS such as .PDP.TR2: only such files of the games
//
// The package is cut into blocks of 32 bytes, one every 16 bytes, and every 32 bytes in a row of every file in GAME\1, 2 and
// 3, at every offset, are looked for among them: so any run of 47 bytes that was copied is found, wherever it lies, and the
// games are read once. A file of folder 1 whose name is in STOCK_DIRECTORY is read from there. Folder 1's trr_* folders and
// the names in GAME_SKIP.txt beside the report (files that are TRR's or the owner's own) are left out.
// Blocks of fewer than eight different values (padding, silence) say nothing and are passed over; nor do blocks whose numbers,
// read as bytes, 16 or 32 bits, each lie within eight of the one before: counters, the corners of triangles, very quiet sound.
// Built with /DRUN=24 /DSTRIDE=2 it finds six joints of a pose in a row: for a few files of ours at a time, see the memory.
// Memory: 20 bytes for every STRIDE bytes of the package, 256 MB, and the largest file. 831 MB of package at 32 and 16: 1.3 GB.
// Exit code 0: nothing found; 1: something found; 2: could not look.
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
#ifndef RUN
#define RUN 32
#define STRIDE 16
#endif
constexpr size_t W = RUN, STEP = STRIDE;

static bool read(const fs::path& p, Bytes& b) {
    // In large pieces: a stream takes 4 KB at a time, and each waits its turn on a busy disk.
    const HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    LARGE_INTEGER size;
    if (f == INVALID_HANDLE_VALUE) return false;
    bool fine = GetFileSizeEx(f, &size) != 0;
    if (fine) b.resize(size_t(size.QuadPart));
    for (size_t at = 0; fine && at < b.size();) {
        DWORD got = 0;
        fine = ReadFile(f, &b[at], DWORD((std::min)(b.size() - at, size_t(16) << 20)), &got, nullptr) && got;
        at += got;
    }
    CloseHandle(f);
    return fine;
}
template <class T, class S> static bool creeps(const unsigned char* p) {
    for (size_t o = 0; o < sizeof(T); ++o) {
        T last, v;
        memcpy(&last, p + o, sizeof v);
        size_t k = o + sizeof v;
        for (; k + sizeof v <= W; k += sizeof v, last = v) {
            memcpy(&v, p + k, sizeof v);
            const S d = S(T(v - last));
            if (d > 8 || d < -8) break;
        }
        if (k + sizeof v > W) return true;
    }
    return false;
}
static bool plain(const unsigned char* p) {
    if (creeps<uint8_t, int8_t>(p) || creeps<uint16_t, int16_t>(p) || creeps<uint32_t, int32_t>(p)) return true;
    unsigned char have[8];
    int n = 0;
    for (size_t k = 0; k < W; ++k) {
        bool seen = false;
        for (int j = 0; j < n; ++j) seen |= have[j] == p[k];
        if (!seen) { if (n == 7) return false; have[n++] = p[k]; }
    }
    return true;
}
// A polynomial over 2^64 that rolls on by a byte.
constexpr uint64_t B = 0x9E3779B97F4A7C15ull;
static uint64_t full(const unsigned char* p) {
    uint64_t h = 0;
    for (size_t k = 0; k < W; ++k) h = h * B + p[k] + 1;
    return h;
}
static uint64_t mix(uint64_t h) { h ^= h >> 31; h *= 0xBF58476D1CE4E5B9ull; return h ^ h >> 29; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) return 2;
    std::ofstream out(argv[1]);
    const fs::path package = argv[2], game = argv[3], stock = argc > 4 ? argv[4] : L"";
    std::set<std::string> skip;
    { std::ifstream f(fs::path(argv[1]).parent_path() / "GAME_SKIP.txt"); std::string s; while (std::getline(f, s)) if (!s.empty()) skip.insert(s); }
    std::vector<fs::path> mine;
    for (auto& e : fs::recursive_directory_iterator(package)) if (e.is_regular_file()) mine.push_back(e.path());
    std::sort(mine.begin(), mine.end());

    // The package's blocks, by hash; which file and where, as one number: the place in all files laid end to end.
    struct Block { uint64_t hash, at; };
    std::vector<Block> blocks;
    std::vector<uint64_t> start;
    uint64_t looked = 0;
    Bytes b;
    for (auto& p : mine) looked += fs::file_size(p);
    blocks.reserve(size_t(looked / STEP));
    uint64_t base = 0;
    for (auto& p : mine) {
        if (!read(p, b)) { out << "cannot read " << p.u8string() << "\n"; return 2; }
        start.push_back(base);
        for (size_t k = 0; k + W <= b.size(); k += STEP) if (!plain(&b[k])) blocks.push_back({mix(full(&b[k])), base + k});
        base += b.size();
    }
    std::sort(blocks.begin(), blocks.end(), [](const Block& x, const Block& y) { return x.hash < y.hash; });
    constexpr uint64_t bits = 1ull << 31;                    // which hashes to look up at all
    std::vector<uint64_t> gate(size_t(bits / 64));
    for (auto& q : blocks) gate[size_t((q.hash & (bits - 1)) / 64)] |= 1ull << (q.hash & 63);
    out << mine.size() << " files of the package, " << (looked >> 20) << " MB, " << blocks.size() << " blocks" << std::endl;

    std::vector<fs::path> games;
    std::vector<std::string> names;
    for (int n = 1; n <= 3; ++n) {
        const fs::path root = game / std::to_wstring(n);
        if (!fs::exists(root)) { out << "no folder " << n << "\n"; return 2; }
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied); it != fs::recursive_directory_iterator(); ++it) {
            const std::string rel = std::to_string(n) + "/" + it->path().lexically_relative(root).generic_u8string();
            const std::string name = it->path().filename().u8string();
            if (it->is_directory()) { if (n == 1 && name.rfind("trr_", 0) == 0) it.disable_recursion_pending(); continue; }
            if (!it->is_regular_file() || skip.count(rel)) continue;
            const std::string ext = it->path().extension().u8string();
            if (argc > 5 && (ext.empty() || std::wstring(argv[5]).find(it->path().extension().wstring()) == std::wstring::npos)) continue;
            if (ext == ".ini" || ext == ".log" || ext == ".bak" || ext == ".bmp") continue;
            const bool kept = n == 1 && !stock.empty() && fs::exists(stock / it->path().filename());
            games.push_back(kept ? stock / it->path().filename() : it->path());
            names.push_back(rel);
        }
    }
    uint64_t top = 1, total = 0;
    for (size_t k = 1; k < W; ++k) top *= B;
    struct Hit { uint64_t places = 0, at = 0, longest = 0, from = 0, last = 0, line = 0; };      // the longest run, and the one under way
    std::map<std::pair<size_t, size_t>, Hit> found;         // file of the package, file of the games
    std::ifstream open;
    size_t which = size_t(-1);
    auto same = [&](uint64_t at, const unsigned char* p, size_t& file) {
        file = size_t(std::upper_bound(start.begin(), start.end(), at) - start.begin()) - 1;
        if (file != which) { open.close(); open.clear(); open.open(mine[file], std::ios::binary); which = file; }
        char q[W];
        open.seekg(std::streamoff(at - start[file]));
        return open.read(q, W) && !memcmp(q, p, W);
    };
    for (size_t g = 0; g < games.size(); ++g) {
        if (!read(games[g], b)) { out << "cannot read " << names[g] << "\n"; return 2; }
        if ((total + b.size()) >> 30 != total >> 30) fprintf(stderr, "%llu GB of the games read\n", (unsigned long long)((total + b.size()) >> 30));
        total += b.size();
        if (b.size() < W) continue;
        uint64_t h = full(b.data());
        for (size_t k = 0;; ++k) {
            const uint64_t m = mix(h);
            if (gate[size_t((m & (bits - 1)) / 64)] >> (m & 63) & 1) {
                auto q = std::lower_bound(blocks.begin(), blocks.end(), m, [](const Block& x, uint64_t v) { return x.hash < v; });
                for (int n = 0; q != blocks.end() && q->hash == m && n < 4; ++q, ++n) {
                    size_t file = 0;
                    if (!same(q->at, &b[k], file)) continue;
                    Hit& e = found[{file, g}];
                    ++e.places;
                    const uint64_t line = k - (q->at - start[file]);             // the same for all of one run
                    if (e.places == 1 || line != e.line || k > e.last + W) { e.line = line; e.from = k; }
                    e.last = k;
                    if (k + W - e.from > e.longest) { e.longest = k + W - e.from; e.at = q->at - start[file] - (k - e.from); }
                }
            }
            if (k + W >= b.size()) break;
            h = (h - (b[k] + 1) * top) * B + b[k + W] + 1;
        }
    }
    out << games.size() << " files of the games, " << (total >> 20) << " MB\n";
    for (auto& [k, v] : found)
        out << "FOUND " << mine[k.first].lexically_relative(package).generic_u8string() << " at " << v.at << ": " << v.places << " places of " << names[k.second] << ", the longest " << v.longest << " bytes\n";
    out << (found.empty() ? "nothing of the games\n" : "SOMETHING OF THE GAMES\n");
    return found.empty() ? 0 : 1;
}
