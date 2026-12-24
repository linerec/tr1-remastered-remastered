// Every .vehicle file the build makes, through the loader the game uses, and what happens when one of them is bad.
//
//     vehicle_files_test        laras_home/vehicles_def, the bases named in laras_home/city/drive.py, and drive.py's own output:
//                               build\kingsmere.vehicle, written by build.ps1 before this test if there is a Python with numpy
//                               (..\thirdparty\cityenv or TRR_PYTHON), or the file KINGSMERE_VEHICLE names
#define _CRT_SECURE_NO_WARNINGS
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../src/pace.h"
#include "../src/vehicle_def.h"

using namespace trmod;
using namespace trmod::veh;

namespace {
int failures = 0;
void must(bool ok, const std::string& text) { std::printf("%s %s\n", ok ? "  ok  " : "  FAIL", text.c_str()); failures += !ok; }
std::string read(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}
std::string joined(const std::vector<std::string>& v, size_t most = 4) {
    std::string s;
    for (size_t i = 0; i < v.size() && i < most; ++i) s += "\n         " + v[i];
    return s;
}
const char* const kHome[] = {"wendover", "wendover_taxi", "moorland90", "aldwych_gt", "aldwych_special", "bus", "motorbike", "bicycle"};
}

int main() {
    std::vector<VehicleFile> home;
    for (const auto& e : std::filesystem::directory_iterator("laras_home/vehicles_def"))
        if (e.path().extension() == ".vehicle") home.push_back({e.path().filename().string(), read(e.path())});
    DefBank first;
    const VehicleFiles h = load_vehicle_files(home, first);
    int there = 0;
    for (const char* n : kHome) there += first.find(n) != nullptr;
    must(h.whole && there == 8, "laras_home/vehicles_def: " + std::to_string(home.size()) + " files, " + std::to_string(first.defs.size()) + " definitions, nothing left out" + joined(first.problems));

    // What Kingsmere's drawings start from: read out of drive.py itself, for a tree without the city's Python.
    {
        const std::string text = read("laras_home/city/drive.py");
        const std::regex row("'(\\w+)':\\s*\\((?:'[^']*'|\"[^\"]*\"),\\s*'(\\w+)',\\s*'(?:fwd|rwd|awd)'");
        int rows = 0;
        std::string wrong;
        for (std::sregex_iterator i(text.begin(), text.end(), row), end; i != end; ++i) {
            ++rows;
            if (!first.find((*i)[2].str().c_str())) wrong += " " + (*i)[1].str() + " from " + (*i)[2].str();
        }
        must(rows >= 20 && wrong.empty(), "drive.py: " + std::to_string(rows) + " kinds, each from a definition that exists" + (wrong.empty() ? "" : "; not:" + wrong));
    }

    // Its output.
    const char* given = std::getenv("KINGSMERE_VEHICLE");
    const std::string kings = given ? given : "build/kingsmere.vehicle";
    std::string town;
    if (std::filesystem::exists(kings)) {
        town = read(kings);
        auto files = home;
        files.push_back({"kingsmere.vehicle", town});
        DefBank b;
        const VehicleFiles r = load_vehicle_files(files, b);
        int written = 0;
        for (size_t at = town.find("[vehicle "); at != std::string::npos; at = town.find("[vehicle ", at + 1)) written += !at || town[at - 1] == '\n';
        must(r.whole && written > 20 && b.defs.size() == first.defs.size() + size_t(written), kings + ": " + std::to_string(written) + " more, all of them good" + joined(b.problems));
        int slow = 0;
        for (VehicleDef d : b.defs) { const float was = d.handling.top_speed; speeds::quicken(d); slow += !(d.handling.top_speed >= was * 1.2f && d.handling.top_speed <= 531); }
        must(!slow, "and all of them made faster, none beyond 530");
    } else std::printf("  --   %s is not there (no Python with numpy beside the tree): the written file is not looked at, only its bases\n", kings.c_str());

    // One bad apple.
    const std::string good = "[vehicle fine_one]\nbase_def = wendover\n[handling]\ntop_speed = 200\n";
    struct Bad { const char* what; VehicleFile file; std::vector<const char*> reason; size_t more; };
    const Bad bad[] = {
        {"a base that does not exist", {"kingsmere.vehicle", good + "[vehicle lame]\nbase_def = westborough\n"}, {"kingsmere.vehicle:5", "lame", "westborough"}, 1},
        {"two that start from each other", {"ring.vehicle", good + "[vehicle a1]\nbase_def = b1\n[vehicle b1]\nbase_def = a1\n"}, {"ring.vehicle", "cycle"}, 1},
        {"a number beyond all measure", {"fast.vehicle", good + "[vehicle comet]\nbase_def = wendover\n[handling]\ntop_speed = 90000\n"}, {"fast.vehicle", "top_speed"}, 1},
        {"another wendover", {"aa_first.vehicle", good + "[vehicle wendover]\nobject = 140\n[handling]\ntop_speed = 20\n"}, {"aa_first.vehicle", "duplicate", "wendover"}, 1},
        {"a file of 600 KB", {"huge.vehicle", good + std::string(600 * 1024, '\n')}, {"huge.vehicle", "left out"}, 0},
        {"a file with a nought in it", {"nought.vehicle", good + std::string(1, '\0')}, {"nought.vehicle", "NUL"}, 0},
        {"a file of ever so many lines", {"long.vehicle", good + std::string(200 * 1024, '\n')}, {"long.vehicle"}, 0},
        {"a header without an end", {"open.vehicle", good + "[vehicle half\nbase_def = wendover\n"}, {"open.vehicle:5"}, 1},
        {"nothing at all", {"empty.vehicle", ""}, {}, 0},
    };
    const auto whole = [&](const DefBank& b) {              // Home's own, to the last number
        for (const char* n : kHome) {
            const VehicleDef *x = first.find(n), *y = b.find(n);
            if (!x || !y || x->handling.top_speed != y->handling.top_speed || x->handling.accel != y->handling.accel || x->object_id != y->object_id || x->body.mass_kg != y->body.mass_kg ||
                x->wheel_count != y->wheel_count || x->spawn_count != y->spawn_count || x->livery_count != y->livery_count) return false;
        }
        return true;
    };
    for (const Bad& q : bad) {
        auto files = home;
        files.push_back(q.file);
        DefBank b;
        const VehicleFiles r = load_vehicle_files(files, b);
        bool told = q.reason.empty();
        if (!told) for (const auto& p : b.problems) { bool all = true; for (const char* w : q.reason) all &= p.find(w) != std::string::npos; told |= all; }
        must(whole(b) && b.defs.size() == first.defs.size() + q.more && told && r.whole == q.reason.empty(),
             std::string(q.what) + ": Home's eight as they were, " + std::to_string(b.defs.size() - (std::min)(b.defs.size(), first.defs.size())) + " more" + joined(b.problems, 2));
    }
    {   // all of them at once, and Kingsmere's beside them
        auto files = home;
        for (const Bad& q : bad) if (std::strcmp(q.file.name.c_str(), "kingsmere.vehicle")) files.push_back(q.file);
        if (!town.empty()) files.push_back({"kingsmere.vehicle", town});
        std::reverse(files.begin(), files.end());
        DefBank b;
        const VehicleFiles r = load_vehicle_files(files, b);
        must(whole(b) && !r.whole && b.find("fine_one") && (town.empty() || b.find("km_saloon")), "all of that at once: Home's eight as they were" + std::string(town.empty() ? "" : ", Kingsmere's too") + ", " + std::to_string(b.problems.size()) + " lines for the log");
    }
    std::printf("%s\n", failures ? "RESULT FAIL" : "RESULT ALL PASS");
    return failures != 0;
}
