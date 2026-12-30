// The exact floor of the country outside Lara's gate. city_world.cpp hooks the engine's question "how high is the floor
// here" and asks here first; country_floor.h explains the file.
#include "strip.h" // JOY strip
#include "common.h"
#include "country_floor.h"
#include "game_tr1.h"
#include "shortage.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

namespace trmod { namespace country {
namespace {
struct Span { const uint8_t *first, *last; int room; }; // JOY home
struct State {
    Field field;
    std::vector<Span> spans;                        // by address
    const uint8_t* rooms = nullptr;
    const uint8_t* seen[3] = {};
    bool asked = false;
    unsigned serial = 0;
};
State st;

const uint8_t* sectors_of(const uint8_t* rooms, int room) {
    return *reinterpret_cast<const uint8_t* const*>(rooms + ptrdiff_t(room) * tr1::ROOM_STRIDE + tr1::ROOM_SECTORS);
}

void load() {
    const std::wstring base = std::wstring(module_dir()) + L"\\DATA\\GYM";
    WIN32_FILE_ATTRIBUTE_DATA phd = {};
    st.field = {};
    ++st.serial;
    if (!GetFileAttributesExW((base + L".PHD").c_str(), GetFileExInfoStandard, &phd)) return;
    std::ifstream in((base + L".LND").c_str(), std::ios::binary);
    if (!in) {
        log("country: no GYM.LND; the floor is the level's own sectors");
        return;
    }
    const std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const char* why = parse(reinterpret_cast<const uint8_t*>(b.data()), b.size(), phd.nFileSizeLow, st.field);
    if (why) { log("country: GYM.LND refused (%s); the floor is the level's own sectors", why); shortage::leave(shortage::Country, shortage::BadFile, why); }
    if (!why) strip::gate(st.field); // JOY strip
    if (!why) log("country: GYM.LND, %d x %d heights", st.field.nx, st.field.nz);
}

// Lara's Home as it lies in memory now. A level keeps its rooms in one place while it runs.
bool at_home() {
    if (*reinterpret_cast<const int32_t*>(g_base + tr1::RVA_LEVEL_NUMBER) != 0) return false;
    const uint8_t* const rooms = tr1::rooms();
    const int n = *reinterpret_cast<const int16_t*>(g_base + tr1::RVA_ROOM_COUNT);
    if (!rooms || n != tr1::HOME_ROOMS) return false;
    const uint8_t* const now[3] = {sectors_of(rooms, 82), sectors_of(rooms, 200), sectors_of(rooms, 253)};
    if (st.asked && rooms == st.rooms && std::equal(now, now + 3, st.seen)) return !st.spans.empty();
    st.asked = true;
    st.rooms = rooms;
    std::copy(now, now + 3, st.seen);
    st.spans.clear();
    shortage::open(shortage::Country, 0, [&] {
        load();
        for (int i = 0; i < n && !st.field.h.empty(); ++i) {
            if (!st.field.has(i) && !st.field.footing.used[i]) continue;
            const uint8_t* const r = rooms + ptrdiff_t(i) * tr1::ROOM_STRIDE;
            const uint8_t* const s = sectors_of(rooms, i);
            const ptrdiff_t count = ptrdiff_t(*reinterpret_cast<const int16_t*>(r + tr1::ROOM_NX)) *
                                    *reinterpret_cast<const int16_t*>(r + tr1::ROOM_NZ);
            if (s && count > 0) st.spans.push_back({s, s + count * tr1::SECTOR_STRIDE, i});
        }
        std::sort(st.spans.begin(), st.spans.end(), [](const Span& a, const Span& b) { return a.first < b.first; });
        return true;
    }, [] { st.field = {}; st.spans.clear(); });          // else the level's own sectors
    return !st.spans.empty();
}
}

const Field& field() {
    at_home();
    return st.field;
}

unsigned field_serial() {
    at_home();
    return st.serial;
}

int floor_at(const void* sector, int x, int z, int sector_floor) {
    if (sector_floor == tr1::NO_HEIGHT || !at_home()) return sector_floor;
    const auto* const s = static_cast<const uint8_t*>(sector);
    auto it = std::upper_bound(st.spans.begin(), st.spans.end(), s, [](const uint8_t* p, const Span& a) { return p < a.first; });
    if (it == st.spans.begin() || s >= (--it)->last) return sector_floor;
    float up;
    int plain=st.field.has(it->room) && height(st.field,float(x),float(z),up)?int(lroundf(float(STREET)-up)):sector_floor;
    if (st.field.footing.used[it->room]) { // JOY home
        const auto* ui = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_IFACE_PTR);
        if (ui && (ui[tr1::IFACE_FLAGS] & tr1::IFACE_NEW_GFX))
            plain=st.field.footing.floor(it->room,x,z,plain);
    }
    return strip::hooks.floor && x>-13000 && x<13000 && z>49000 && z<72000 ? strip::hooks.floor(x,z,plain):plain; // JOY strip
}
} }  // namespace trmod::country
