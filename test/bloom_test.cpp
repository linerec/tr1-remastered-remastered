#include "../src/city_bloom.h"
#include <cassert>
#include <cmath>
#include <cstdlib>

using namespace trmod::city;

static void spans() {
    File f;
    assert(!bloom_spans(f, 1, 6));
    f.count = 1;
    f.raw.resize(64);
    File::Section s = {{'B','L','O','M'}, 8, 56, 8};
    memcpy(f.raw.data()+32, &s, sizeof s);
    uint32_t a[] = {2, 4};
    memcpy(f.raw.data()+56, a, 8);
    assert(bloom_spans(f, 1, 6) && !bloom_spans(f, 2, 6) && !bloom_spans(f, 1, 5));
    for (int i : {0, 1}) {
        memset(f.raw.data()+56+4*i, 255, 4);
        assert(!bloom_spans(f, 1, 6));
        memcpy(f.raw.data()+56, a, 8);
    }
}

static void fitted(const wchar_t* file) {
    File f;
    std::string why;
    assert(f.load(file, why));
    size_t nt, np, ns, nc;
    const auto* th = f.get<Thing>("THNG", nt);
    const auto* text = f.get<char>("PNAM", np);
    const auto* ground = f.get<uint8_t>("SURF", ns);
    f.get<Chunk>("CHNK", nc);
    const auto* span = bloom_spans(f, nc, nt);
    assert(span && th && ground && text && ns == size_t(f.size)*f.size*16);
    std::vector<std::string> names;
    for (size_t i = 0; i < np;) {
        const size_t n = strnlen(text+i, np-i);
        assert(i+n < np);
        names.emplace_back(text+i, n);
        i += n+1;
    }
    // Check the fitted file independently of the Python spatial index.
    struct Entry { float x, y, z, dx, dz, half; };
    std::vector<Entry> doors;
    size_t nf, ng;
    const auto* fac = f.get<Facade>("FACD", nf);
    const auto* grid = f.get<uint16_t>("GRID", ng);
    assert(fac && grid);
    for (size_t i = 0; i < nf; ++i) {
        const auto& a = fac[i];
        for (unsigned j = 0; j < a.cols; ++j) {
            // Ground modules in facade.MODULES, including service doors and arcades.
            switch (grid[a.grid+j]) {
            case 4: case 13: case 26: case 39: case 42: case 43: case 44: case 45: case 47: case 48:
                float offset = (float(j)+.5f)*a.cell[0];
                doors.push_back({a.o[0]+offset*a.along[0],a.o[1],a.o[2]+offset*a.along[1],
                                 a.along[0],a.along[1],a.cell[0]*.5f});
            }
        }
    }
    assert(!doors.empty());
    std::vector<Thing> fountains;
    for (size_t i = 0; i < span[0]; ++i)
        if (names.at(th[i].mesh-f.first_prop) == "fountain") fountains.push_back(th[i]);
    const unsigned side = f.size/f.chunk, edge = f.chunk*1024;
    size_t at = span[0];
    int trees = 0, bulbs = 0, late = 0, summer = 0;
    for (unsigned c = 0; c < nc; ++c) {
        assert(at == span[2*c]);
        for (unsigned i = 0; i < span[2*c+1]; ++i) {
            const auto& t = th[at++];
            const auto& n = names.at(t.mesh-f.first_prop);
            unsigned x = unsigned(t.p[0]), z = unsigned(t.p[2]);
            assert(x/edge*side+z/edge == c);
            if (n == "tree_e" || n == "bloom_daff" || n == "bloom_crocus" || n == "bloom_seeds")
                for (const auto& door : doors) {
                    float u = t.p[0]-door.x, v = t.p[2]-door.z;
                    if (std::abs(u)>5000 || std::abs(v)>5000 || std::abs(t.p[1]-door.y)>300) continue;
                    float out = u*door.dz-v*door.dx;
                    assert(out < -200 || out > 1700 || std::abs(u*door.dx+v*door.dz)>door.half+180);
                }
            if (n == "tree_e") {
                assert(ground[x/256*f.size*4+z/256] == 1);
                for (const auto& q : fountains)
                    assert(std::hypot(t.p[0]-q.p[0], t.p[2]-q.p[2]) > 3200);
                ++trees;
            }
            if (n.find("bloom_") != 0) continue;
            assert(t.flags == 0x2000 && t.seed >> 18 == 8192);
            if (n == "bloom_daff" || n == "bloom_crocus" || n == "bloom_seeds") {
                for (unsigned u = (x-260)/256; u <= (x+260)/256; ++u)
                    for (unsigned v = (z-260)/256; v <= (z+260)/256; ++v)
                        assert(ground[u*f.size*4+v] == 3);
                if (n == "bloom_seeds") {
                    assert(within_days(t.seed, 350) && within_days(t.seed, 40) && !within_days(t.seed, 172));
                    ++late;
                } else {
                    assert(within_days(t.seed, 88) && !within_days(t.seed, 172));
                    ++bulbs;
                }
            }
            if (n == "bloom_box" || n == "bloom_bed" || n == "bloom_basket") {
                assert(within_days(t.seed, 172) && within_days(t.seed, 232) && !within_days(t.seed, 350));
                ++summer;
            }
        }
    }
    assert(at == nt && trees >= 4 && bulbs > 100 && late > 10 && summer > 100);
    printf("%zu plant rows, %d cherries, %d bulbs, %d winter clumps, %d summer displays\n",
           at-span[0], trees, bulbs, late, summer);
}

int main() {
    spans();
    for (int start : {0, 58, 309, 364})
        for (int length : {1, 60, 365})
            for (int d = 0; d < 365; ++d) {
                unsigned seed = 0x80000000u | start | ((start+length-1)%365 << 9);
                assert(within_days(seed, d) == ((d+365-start)%365 < length));
            }
    wchar_t path[1024];
    size_t n = 0;
    if (!_wgetenv_s(&n, path, 1024, L"KINGSMERE_BLOOM") && n) fitted(path);
}
