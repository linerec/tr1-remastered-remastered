// The page of a report: it shows what was typed as text, whatever that is, and nothing of the PC's owner.
#include "../src/report.h"
#include "../src/common.h"
#include <cstdio>
#pragma comment(lib, "gdi32")
#include <fstream>
namespace trmod {
uint8_t* g_base = nullptr;
const wchar_t* cfg_dir() { return L"E:\\Games\\Tomb Raider I-III Remastered\\1"; }
void log(const char*, ...) {}
HWND game_window() { return nullptr; }
bool in_any_level() { return false; }
}
int main(int argc, char** argv) {
    using namespace trmod;
    using namespace trmod::report;
    int bad = 0;
    const auto check = [&](bool ok, const char* what) { printf("%s %s\n", ok ? "[PASS]" : "[FAIL]", what); bad += !ok; };
    SetEnvironmentVariableW(L"USERPROFILE", L"C:\\Users\\Some.Body");
    SetEnvironmentVariableW(L"USERNAME", L"Some.Body");
    SetEnvironmentVariableW(L"COMPUTERNAME", L"MYPC-77");
    const std::string c = clean("dir=e:\\games\\Tomb Raider I-III Remastered\\1\\trr_city\nE:\\Games\\Tomb Raider I-III Remastered\\tomb123.exe\nc:\\users\\some.body\\AppData some.body on mypc-77\nD:\\Users\\Other One\\x");
    check(c == "dir=1\\trr_city\nGAME\\tomb123.exe\nHOME\\AppData USER on PC\nD:\\Users\\USER\\x", "folders, user and PC are taken out");
    Draft d;
    d.kind = Story;
    d.text = L"</textarea><script>alert(1)</script> \"quoted\" & \uB77C\uB77C\r\nsecond line";
    d.facts = "TRR 9.9\n";
    d.log = "a ``` b";
    d.bmp = "BM123";
    for (const bool ko : {false, true}) {
        d.korean = ko;
        const std::string p = page(d);
        check(p.find("<script>alert") == std::string::npos && p.find("&lt;/textarea&gt;&lt;script&gt;alert(1)") != std::string::npos, "what was typed stays text");
        check(p.find("value=\"[Story] &lt;/textarea") != std::string::npos && p.find("&quot;quoted&quot; &amp; \xEB\x9D\xBC\xEB\x9D\xBC\"") != std::string::npos, "its first line is the title");
        check(p.find("second line") != std::string::npos && p.find("TRR 9.9") != std::string::npos && p.find("a ''' b") != std::string::npos && p.find("data:image/bmp;base64,Qk0xMjM=") != std::string::npos, "words, facts, log and picture are in");
        check(p.find("id=\"now\"") != std::string::npos && p.find("id=\"with\"") != std::string::npos, "one button sends it, with or without the picture");
        if (argc > 1) std::ofstream(std::string(argv[1]) + (ko ? "_ko.html" : "_en.html"), std::ios::binary) << p;
    }
    d.sent = "ABC234";
    const std::string copy = page(d);
    check(copy.find("ABC234") != std::string::npos && copy.find("id=\"now\"") == std::string::npos, "the copy of a sent one has its number and no button to send it again");
    std::string line;
    const std::string f = form(d, "\xFF\xD8\xFF picture", line);
    size_t parts = 0;
    for (size_t i = 0; (i = f.find("--" + line + "\r\n", i)) != std::string::npos; ++i) ++parts;
    check(parts == 6 && f.substr(f.size() - line.size() - 6) == "--" + line + "--\r\n", "the form for the server has its six parts and an end");
    if (argc > 1) std::ofstream(std::string(argv[1]) + "_form.bin", std::ios::binary) << line << "\n" << f;
    printf(bad ? "RESULT: FAIL (%d)\n" : "RESULT: ALL PASS\n", bad);
    return bad;
}
