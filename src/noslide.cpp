// Sure Footing: Lara never slides down steep slopes. She lands on them and stands, and (walk_slopes=1) can walk,
// run and step on them like on flat ground, up and down.
//
// Engine (tomb1_orig.dll, D; constants in game_tr1.h):
//   * TestLaraSlide 0x266A0 is what starts a slide: every ground collision routine (col_stop, col_walk, landing...)
//     asks it, and at a floor tilt of 3 or more it switches her to the slide / slide-back animation and returns 1.
//     While the mod is on the hook answers 0 ("not steep") without calling it, so the caller does what it does on
//     flat ground: shift her out of walls and put her feet on the floor.
//   * A slide already running when the mod is switched on (or one started some other way) is turned into the
//     standing animation before LaraControl.
//   * GetCollisionInfo 0x6890 treats a steep slope ahead as a wall (slopes_are_walls) or a drop (slopes_are_pits)
//     in most states, so she would stand but could not walk off. With walk_slopes=1 those two flags are cleared,
//     only for her own collision inside LaraControl (between this mod's pre and post).
#include "city_tops.h"
#include "city_wild_slide.h"
#include "common.h"
#include "engine.h"

namespace trmod {
namespace tr1 = both;
namespace {

using TestSlideFn = int(__fastcall*)(uint8_t*, uint8_t*);
using CollInfoFn = void(__fastcall*)(uint8_t*, int, int, int, int16_t, int);
eng::Orig<TestSlideFn> g_orig_slide;
eng::Orig<CollInfoFn> g_orig_coll;
bool g_walk_slopes = true;
bool g_in_lara = false;   // inside LaraControl (game thread)
int g_logged = 0;

bool on_chute(uint8_t* item,int8_t& x,int8_t& z) {
    const auto tilt=city::wild::chute();
    return tilt && item && !eng::two() && tilt(item,x,z);
}

int __fastcall test_slide_hook(uint8_t* item, uint8_t* coll) {
    int8_t sx,sz;
    if (on_chute(item,sx,sz)) {
        coll[tr1::COLL_TILT_X]=uint8_t(sx);
        coll[tr1::COLL_TILT_Z]=uint8_t(sz);
        return g_orig_slide(item,coll);
    }
    if (noslide_mod.on) {
        if (g_logged < 40) {
            const int tx = static_cast<int8_t>(coll[tr1::COLL_TILT_X]), tz = static_cast<int8_t>(coll[tr1::COLL_TILT_Z]);
            if (tx >= 3 || tx <= -3 || tz >= 3 || tz <= -3) {
                ++g_logged;
                log("noslide: standing on a steep slope (tilt %d,%d) instead of sliding", tx, tz);
            }
        }
        return 0;
    }
    return g_orig_slide(item, coll);
}

void __fastcall coll_info_hook(uint8_t* coll, int x, int y, int z, int16_t room, int height) {
    if (noslide_mod.on && g_walk_slopes && g_in_lara)
        *reinterpret_cast<uint16_t*>(coll + tr1::COLL_FLAGS) &=
            static_cast<uint16_t>(~(tr1::COLL_SLOPES_ARE_WALLS | tr1::COLL_SLOPES_ARE_PITS));
    g_orig_coll(coll, x, y, z, room, height);
    int8_t tx, tz;                                          // a windscreen has no tilt in the level's data
    if (g_in_lara && !eng::two() && (on_chute(tr1::lara_item(),tx,tz) || city::tops::lean(x, z, tx, tz))) {
        coll[tr1::COLL_TILT_X] = uint8_t(tx); coll[tr1::COLL_TILT_Z] = uint8_t(tz);
    }
}

// A running slide becomes the standing animation, the way the engine itself stops her (anim 11, state 2/2, speed 0).
void stand_up(uint8_t* item) {
    uint8_t* anims = *reinterpret_cast<uint8_t**>(g_base + tr1::RVA_ANIMS_PTR);
    if (!anims) return;
    const int16_t first = *reinterpret_cast<int16_t*>(anims + tr1::ANIM_STOP * tr1::ANIM_STRIDE + tr1::ANIM_FIRST_FRAME);
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_ANIM) = tr1::ANIM_STOP;
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_FRAME) = first;
    *reinterpret_cast<int32_t*>(item + tr1::ITEM_STATE) = (tr1::ST_STOP << 16) | tr1::ST_STOP;
    *reinterpret_cast<int16_t*>(item + tr1::ITEM_SPEED) = 0;
}

void noslide_pre() {
    g_in_lara = true;
    if (!noslide_mod.on) return;
    __try {
        uint8_t* item = tr1::lara_item();
        if (!item || *reinterpret_cast<int16_t*>(item + tr1::ITEM_HITPOINTS) < 1) return;
        if (*reinterpret_cast<uint16_t*>(item + tr1::ITEM_FLAGS) & tr1::ITEM_AIRBORNE) return;
        const int16_t st = *reinterpret_cast<int16_t*>(item + tr1::ITEM_STATE);
        if (st == tr1::ST_SLIDE || st == tr1::ST_SLIDE_BACK) {
            int8_t x,z;
            if (on_chute(item,x,z)) return;
            stand_up(item);
            if (g_logged++ < 40) log("noslide: slide stopped, standing");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        noslide_mod.on = false;
        log("noslide: access violation; switched off");
    }
}

void noslide_post() { g_in_lara = false; }

bool noslide_init() {
    if (!cfg_int(L"noslide", L"enabled", 1)) return false;
    g_walk_slopes = cfg_int(L"noslide", L"walk_slopes", 1) != 0;
    if (!g_orig_slide) {
        static const uint8_t slide_bytes[10] = {0x40, 0x53, 0x44, 0x0F, 0xBE, 0x9A, 0x88, 0x00, 0x00, 0x00};
        static const uint8_t coll_bytes[5] = {0x40, 0x53, 0x55, 0x56, 0x57};
        void* o1 = nullptr;
        void* o2 = nullptr;
        if (!install_entry_hook(g_base + tr1::RVA_TEST_SLIDE, slide_bytes, sizeof(slide_bytes), 10,
                                reinterpret_cast<void*>(&test_slide_hook), &o1)) {
            log("noslide: TestLaraSlide hook not installed; mod unavailable");
            return false;
        }
        g_orig_slide = reinterpret_cast<TestSlideFn>(o1);
        eng::also(tr1::RVA_TEST_SLIDE, reinterpret_cast<void*>(&test_slide_hook), g_orig_slide, "TestLaraSlide");
        if (install_entry_hook(g_base + tr1::RVA_COLL_INFO, coll_bytes, sizeof(coll_bytes), 5,
                               reinterpret_cast<void*>(&coll_info_hook), &o2)) {
            g_orig_coll = reinterpret_cast<CollInfoFn>(o2);
            eng::also(tr1::RVA_COLL_INFO, reinterpret_cast<void*>(&coll_info_hook), g_orig_coll, "GetCollisionInfo");
        } else {
            g_walk_slopes = false;   // still no sliding; she just cannot walk onto steep slopes
            log("noslide: GetCollisionInfo hook not installed; walk_slopes off");
        }
    }
    noslide_mod.on = cfg_int(L"noslide", L"default_on", 0) != 0;
    log("noslide: hooked TestLaraSlide +0x%X%s; walk_slopes=%d default_on=%d", tr1::RVA_TEST_SLIDE.one,
        g_orig_coll ? " and GetCollisionInfo" : "", (int)g_walk_slopes, (int)noslide_mod.on);
    return true;
}

}  // namespace

Mod noslide_mod = {"noslide", "Sure Footing (no sliding on slopes)", noslide_init, noslide_pre, noslide_post, nullptr,
                   false, false, BOTH_ON_FOOT};

}  // namespace trmod
