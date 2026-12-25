// A newer TRR over the one that is here: what has to come, change and go, and doing it so that a stop halfway leaves
// the old version whole. No window and no network here (update_ui.cpp, update_net.cpp). docs/UPDATES.md has the format.
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace trmod {
namespace update {

struct Pack { std::string tag, name; uint64_t size = 0; };
struct File {
    std::string part, path, since, sha;
    uint64_t size = 0;
    enum From { Nowhere, Plain, Packed } from = Nowhere;   // Plain: trr_update\files\PATH beside the list
    bool lzms = false;
    int pack = -1;
    uint64_t at = 0, stored = 0;
};
struct Gone { std::string path, since; };
struct List {
    std::string version, note;
    std::map<std::string, std::string> parts;              // name: the file that shows the part is installed ("-": always)
    std::vector<Pack> packs;
    std::vector<File> files;
    std::vector<Gone> gone;
    std::multimap<std::string, std::string> was;           // path: what earlier versions shipped there
};
struct Count { int added = 0, changed = 0, removed = 0; };

struct Plan {
    std::vector<const File*> put;                          // tomb1.dll is the last
    std::vector<std::string> remove;
    std::vector<std::string> yours;                        // changed by the player: a copy is kept in trr_update\yours
    std::vector<std::string> lacking;                      // wrong here, and the list has no source for it
    uint64_t write = 0, fetch = 0;
};

struct Progress { std::atomic<uint64_t> done{0}, total{0}; std::atomic<bool> stop{false}; };
// Fetches bytes [at, at + n) of a pack into a file.
using Fetch = std::function<bool(const Pack&, uint64_t at, uint64_t n, const std::wstring& to, Progress&, std::string& why)>;

bool safe_path(const std::string& p);
int newer(const std::string& a, const std::string& b);     // > 0: a is newer than b
bool parse(const std::string& text, List& out, std::string& why);
bool has_part(const std::wstring& dir, const List& l, const std::string& part);
Count since(const std::wstring& dir, const List& l, const std::string& mine);   // for the question, by the list alone
bool plan(const std::wstring& dir, const List& l, Plan& out, Progress& p, std::string& why);
bool stage(const std::wstring& dir, const List& l, const Plan& pl, const Fetch& fetch, Progress& p, std::string& why);
bool apply(const std::wstring& dir, const List& l, const Plan& pl, std::string& why);
// At every start, before anything else: finishes or takes back what a stop has left. Returns a line for the log, or "".
std::string recover(const std::wstring& dir, const std::string& running);
bool read_text(const std::wstring& path, std::string& out, size_t limit = 8u << 20);
void drop_local(const std::wstring& dir);                  // the list and files of a finished or outdated local update

}  // namespace update
}  // namespace trmod
