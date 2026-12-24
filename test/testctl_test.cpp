// Offline test for testctl.h: the key names a `hold` takes, and the PNG it writes (checked byte by byte where the
// format fixes them; build\testctl_test.png is left for a viewer).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/testctl.h"

using namespace trmod;

static int g_fail = 0;
static void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++g_fail;
}

static uint32_t be32(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<uint32_t>(b[at]) << 24 | b[at + 1] << 16 | b[at + 2] << 8 | b[at + 3];
}

int main() {
    testctl::ViewSweep sweep;
    std::istringstream spec("9 8 90 0 45"), invalid("40 0 10 0 30"), stop("0");
    int16_t yaw=24576, pitch=0;
    check(sweep.read(spec), "sweep parsed");
    for (int i=0;i<9;++i) {
        sweep.step(yaw,pitch);
        if (i==2) check(yaw==-24576 && pitch==4096,"yaw wraps past 180");
        if (i==4) check(yaw==24576 && pitch==8192,"high pitch");
    }
    check(!sweep.left && yaw==24576 && !pitch,"one full cycle");
    check(!sweep.read(invalid) && !sweep.left && sweep.read(stop),"invalid period and cancel");
    uint32_t k = 0;
    testctl::DashKey dash{};
    check(testctl::parse_keys("fwd+shift", k, &dash) && k == 1 && dash == testctl::DashKey::Left, "left Shift outside game flags");
    check(testctl::parse_keys("walk+rshift+fwd", k, &dash) && k == 0x81 && dash == testctl::DashKey::Right, "right Shift and walk");
    check(testctl::parse_keys("vkey+fwd", k, &dash) && k == 1 && dash == testctl::DashKey::V, "old Dash key");
    check(testctl::parse_keys("fwd", k, &dash) && dash == testctl::DashKey::None, "release modifier on next hold");
    check(!testctl::parse_keys("shift+vkey", k, &dash), "reject ambiguous test keys");
    check(testctl::parse_keys("fwd", k) && k == 1, "fwd = 1");
    check(testctl::parse_keys("fwd+jump", k) && k == 0x11, "fwd+jump = 0x11");
    check(testctl::parse_keys("action", k) && k == (0x40 | 0x2000000), "action: the classic and the Modern Controls bit");
    check(testctl::parse_keys("0x880", k) && k == 0x880, "a hex mask");
    check(!testctl::parse_keys("fwd+fly", k) && !testctl::parse_keys("", k) && !testctl::parse_keys("0xZZ", k),
          "unknown names, nothing, bad hex: refused");

    const int w = 300, h = 250;   // 300 * 4 + 1 = 1201 bytes a row: several stored blocks of 65535
    std::vector<uint8_t> px(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &px[(static_cast<size_t>(y) * w + x) * 4];
            p[0] = static_cast<uint8_t>(x); p[1] = static_cast<uint8_t>(y); p[2] = 128; p[3] = 255;
        }
    std::vector<uint8_t> png;
    testctl::png_encode(w, h, px.data(), png);
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    check(png.size() > 8 && memcmp(png.data(), sig, 8) == 0, "PNG signature");
    check(be32(png, 8) == 13 && memcmp(&png[12], "IHDR", 4) == 0 && be32(png, 16) == w && be32(png, 20) == h &&
              png[24] == 8 && png[25] == 6,
          "IHDR: 300 x 250, 8-bit RGBA");
    const size_t idat = 8 + 25;
    const size_t raw = static_cast<size_t>(h) * (w * 4 + 1), blocks = (raw + 65534) / 65535;
    check(memcmp(&png[idat + 4], "IDAT", 4) == 0 && be32(png, idat) == 2 + raw + blocks * 5 + 4,
          "IDAT: zlib header, the rows in stored blocks, adler32");
    check(png.size() == idat + 12 + be32(png, idat) + 12 && memcmp(&png[png.size() - 8], "IEND", 4) == 0, "IEND last");

    // Round 6: test-only `cam orbit` / `cam off` parser & orbit eye math
    {
        testctl::CamCmd cc{};
        check(testctl::parse_cam_command("off", cc) && cc.kind == testctl::CamCmdKind::Off, "cam off parses");
        check(testctl::parse_cam_command("orbit 90 15 1600", cc) && cc.kind == testctl::CamCmdKind::Orbit &&
                  cc.target == testctl::CamTargetKind::Lara && std::fabs(cc.yaw_deg - 90.0f) < 0.01f &&
                  std::fabs(cc.pitch_deg - 15.0f) < 0.01f && std::fabs(cc.dist - 1600.0f) < 0.01f,
              "cam orbit defaults to target lara");
        check(testctl::parse_cam_command("orbit 180 12 1450 target veh 50", cc) &&
                  cc.kind == testctl::CamCmdKind::Orbit && cc.target == testctl::CamTargetKind::Vehicle &&
                  cc.veh_inst_id == 50,
              "cam orbit target veh <inst> parses");
        check(testctl::parse_cam_command("orbit -90 20 1500 target lara", cc) &&
                  cc.target == testctl::CamTargetKind::Lara,
              "cam orbit target lara parses");
        check(!testctl::parse_cam_command("orbit 90 15 50", cc) &&
                  !testctl::parse_cam_command("orbit 90 15 1500 target veh -1", cc) &&
                  !testctl::parse_cam_command("orbit 90 15 1500 target bogus", cc) &&
                  !testctl::parse_cam_command("off extra", cc),
              "cam invalid commands refused");

        float ex = 0, ey = 0, ez = 0;
        // Target facing +Z (yaw 0): 0=behind (-Z), +90=right (+X), 180=front (+Z), pitch>0 above (-Y)
        testctl::compute_orbit_eye(1000.0f, 2500.0f, 5000.0f, 0.0f, 0.0f, 0.0f, 1000.0f, ex, ey, ez);
        check(std::fabs(ex - 1000.0f) < 1.0f && std::fabs(ey - 2500.0f) < 1.0f && std::fabs(ez - 4000.0f) < 1.0f,
              "cam orbit yaw=0 sits behind target (-Z)");
        testctl::compute_orbit_eye(1000.0f, 2500.0f, 5000.0f, 0.0f, 90.0f, 30.0f, 1000.0f, ex, ey, ez);
        check(std::fabs(ex - 1866.0f) < 2.0f && std::fabs(ey - 2000.0f) < 2.0f && std::fabs(ez - 5000.0f) < 1.0f,
              "cam orbit yaw=+90 pitch=+30 sits elevated on right/driver side (+X, -Y)");
        testctl::compute_orbit_eye(1000.0f, 2500.0f, 5000.0f, 0.0f, 180.0f, 0.0f, 1000.0f, ex, ey, ez);
        check(std::fabs(ex - 1000.0f) < 1.0f && std::fabs(ey - 2500.0f) < 1.0f && std::fabs(ez - 6000.0f) < 1.0f,
              "cam orbit yaw=180 sits in front of target (+Z)");
        // Target facing +X (yaw +pi/2): right is -Z, behind is -X
        const float kHalfPi = 1.57079632679f;
        testctl::compute_orbit_eye(1000.0f, 2500.0f, 5000.0f, kHalfPi, 90.0f, 0.0f, 1000.0f, ex, ey, ez);
        check(std::fabs(ex - 1000.0f) < 1.0f && std::fabs(ez - 4000.0f) < 1.0f,
              "cam orbit rotates cleanly with target yaw (+90 deg target => right side is -Z)");
    }

    // Round 6: animtool `playclip` parser
    {
        testctl::PlayclipCmd pc{};
        check(testctl::parse_playclip_command("stop", pc) && pc.kind == testctl::PlayclipKind::Stop,
              "playclip stop parses");
        check(testctl::parse_playclip_command("mot aldwych.enter.right", pc) &&
                  pc.kind == testctl::PlayclipKind::Mot && std::strcmp(pc.clip_name, "aldwych.enter.right") == 0 &&
                  pc.start_frame == 0,
              "playclip mot <name> defaults start_frame=0");
        check(testctl::parse_playclip_command("mot aldwych.enter.right 12", pc) &&
                  pc.kind == testctl::PlayclipKind::Mot && pc.start_frame == 12,
              "playclip mot <name> <start_frame> parses");
        check(testctl::parse_playclip_command("pdp 1225 4", pc) &&
                  pc.kind == testctl::PlayclipKind::Pdp && pc.anim_id == 1225 && pc.start_frame == 4,
              "playclip pdp <anim_id> <start_frame> parses");
        check(!testctl::parse_playclip_command("mot", pc) &&
                  !testctl::parse_playclip_command("mot clip -1", pc) &&
                  !testctl::parse_playclip_command("pdp -5", pc) &&
                  !testctl::parse_playclip_command("stop extra", pc) &&
                  !testctl::parse_playclip_command("bogus 1", pc),
              "playclip invalid syntax refused");
    }

    // Round 8: solo/trailing `wait N` waits all N ticks instead of returning immediately
    {
        auto simulate_queue = [](std::vector<int> cmds) -> int {
            // cmd > 0 => `wait <cmd>`, cmd == 0 => instant command
            int pending = 0;
            size_t idx = 0;
            int polls = 0;
            while (polls < 1000) {
                ++polls;
                if (testctl::wait_tick_consume(pending)) continue;
                bool paused = false;
                while (idx < cmds.size()) {
                    const int c = cmds[idx++];
                    if (c > 0 && testctl::wait_command_begin(pending, c)) {
                        paused = true;
                        break;
                    }
                }
                if (!paused && pending <= 0) break;
            }
            return polls - 1; // total wait ticks elapsed before completion poll
        };
        check(simulate_queue({5}) == 5, "Round 8: solo trailing `wait 5` waits exactly 5 polls");
        check(simulate_queue({1}) == 1, "Round 8: solo trailing `wait 1` waits exactly 1 poll");
        check(simulate_queue({0}) == 0, "Round 8: instant command waits 0 polls");
        check(simulate_queue({0, 4, 0}) == 4, "Round 8: mid-queue `wait 4` waits exactly 4 polls");
        check(simulate_queue({0, 3, 2}) == 5, "Round 8: consecutive `wait 3` + trailing `wait 2` waits 5 polls");
    }

    FILE* f = nullptr;
    if (fopen_s(&f, "build\\testctl_test.png", "wb") == 0 && f) {
        fwrite(png.data(), 1, png.size(), f);
        fclose(f);
    }
    printf(g_fail ? "RESULT: %d FAILED\n" : "RESULT: ALL PASS\n", g_fail);
    return g_fail ? 1 : 0;
}
