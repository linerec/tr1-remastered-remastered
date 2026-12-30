// A level file made here, with one picture in it, read back; and the same one cut short at every length.
#include <cstdio>
#include <cstdlib>
#include "../src/flat_pictures.h"
#include "../src/flat_places.h"
using namespace trmod::flat;
static std::vector<uint8_t> file;
template <class T> static void put(T v) { const auto* p = reinterpret_cast<const uint8_t*>(&v); file.insert(file.end(), p, p + sizeof v); }
static void zeros(size_t n) { file.insert(file.end(), n, 0); }
static int bad = 0;
static void is(bool ok, const char* what) { if (!ok) { ++bad; std::printf("NOT %s\n", what); } }
int main() {
    put<uint32_t>(0x20); put<uint32_t>(1);
    const size_t sheet = file.size(); zeros(65536);
    put<uint32_t>(0); put<uint16_t>(1);
    zeros(16); put<uint32_t>(3); zeros(6); put<uint16_t>(1); zeros(32); put<uint16_t>(2); put<uint16_t>(3); zeros(48); zeros(2); put<uint16_t>(1); zeros(18); put<uint16_t>(1); zeros(18); zeros(4);
    for (int size : {2, 2, 4, 32, 6, 8, 2, 4, 2, 18, 32, 20}) { put<uint32_t>(2); zeros(size_t(size) * 2); }
    put<uint32_t>(2); zeros(16);
    put<uint16_t>(0); file.push_back(10); file.push_back(20); put<uint16_t>(3 << 8 | 255); put<uint16_t>(1 << 8 | 255); put<int16_t>(-280); put<int16_t>(-464); put<int16_t>(280); put<int16_t>(0);
    put<uint32_t>(1); put<int32_t>(193); put<int16_t>(-1); put<int16_t>(1);
    put<uint32_t>(1); zeros(16); put<uint32_t>(1); zeros(16); put<uint32_t>(1); zeros(20); put<uint32_t>(1); zeros(2); zeros(12);
    put<uint32_t>(1); zeros(2); put<uint32_t>(1); zeros(22); zeros(32 * 256);
    const size_t colours = file.size(); zeros(768);
    file[sheet + 21 * 256 + 12] = 7; file[colours + 21] = 63; file[colours + 22] = 32; file[colours + 23] = 0;
    Pictures p; Art a;
    is(p.read(file), "read");
    is(p.get(193, a) && a.w == 4 && a.h == 2 && a.top == -464 && a.right == 280, "its size");
    is(a.dots.size() == 8 && a.dots[6] == 0xFF0082FFu && a.dots[5] == 0, "its dots");
    is(!p.get(194, a), "no other");
    for (size_t n = 0; n + 1 < file.size(); n += n < 65536 ? 4099 : 1) { std::vector<uint8_t> part(file.begin(), file.begin() + ptrdiff_t(n)); Pictures q; if (q.read(part)) { is(false, "a file cut short is refused"); break; } }
    for (int i = 0; i < kStands; ++i) for (int k = 0; k < i; ++k) {
        const double x = stands[i].x - stands[k].x, y = stands[i].y - stands[k].y, z = stands[i].z - stands[k].z;
        is(x * x + y * y + z * z > 3000. * 3000., "two of them too near one another");
    }
    is(stands[kStands - 1].picture == Relic, "the last of them");
    // the player's own levels, when they are given
    for (const char* dir = std::getenv("TR1_DATA"); dir;) {
        for (const Source& s : sources) {
            char path[600]; std::snprintf(path, sizeof path, "%s/%ls.PHD", dir, s.file);
            std::FILE* f = std::fopen(path, "rb"); if (!f) { is(false, path); continue; }
            std::fseek(f, 0, SEEK_END); std::vector<uint8_t> d(size_t(std::ftell(f))); std::fseek(f, 0, SEEK_SET); is(std::fread(d.data(), 1, d.size(), f) == d.size(), "whole"); std::fclose(f);
            Pictures q; is(q.read(d) && q.get(s.id, a), s.name);
            std::printf("%-9s %3d x %3d dots, %d..%d, %d..%d\n", s.name, a.w, a.h, a.left, a.right, a.top, a.bottom);
        }
        break;
    }
    std::printf(bad ? "FAILED %d\n" : "ok\n", bad);
    return bad != 0;
}
