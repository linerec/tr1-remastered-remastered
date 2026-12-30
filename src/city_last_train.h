// The 23:47 as known above ground. Control thread except for the newspaper and the lit train.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include "city_mind.h"
#include "last_train_words.h"

namespace trmod { namespace lasttrain {
enum Gift : uint8_t { Undecided, Courier, MrsVale, Museum };
struct Book {
    uint32_t version = 0x37343254;
    int start = -1, glass = -1, finish = -1, given = -1;
    uint16_t returned = 0;
    Gift gift = Undecided;
    uint8_t lady = 0, paper = 0, borrower = 0, key = 0, visit = 0, heard = 0;
    int questions = 0;
    bool knows() const { return lady || paper; }
    bool free() const { return finish >= 0 && !gift; }
};
struct Progress { unsigned leaves = 0, umbrellas = 0; bool lamp = false, done = false; };
inline Book book;
inline Progress stage;
inline std::atomic<bool> lit{false};
inline std::atomic<int> issue{-1};
inline bool restored() { return lit.load(); }
inline bool printed(int day) {
    const int first = issue.load();
    return first >= 0 && (day + 365 - first) % 365 < 7;
}
inline void publish() {
    lit = book.finish >= 0;
    issue = book.gift == Courier ? (book.given / 1440 + 87) % 365 : -1;
}
inline void progress(Progress now, int minute) {
    if (book.start < 0) book.start = minute;
    stage = now;
    if (book.gift == Courier && minute/1440 >= book.given/1440 + 7 && issue.load() >= 0) issue = -1;
    if (now.done && book.finish < 0) {
        book.finish = minute;
        book.key = 1;
        publish();
    }
}
inline bool give(Gift to, int minute) {
    if (!book.free() || !to) return false;
    book.gift = to;
    book.given = minute;
    publish();
    return true;
}
inline bool fresh(int minute) { return book.gift && minute >= book.given && minute - book.given < 7 * 1440; }
inline bool evening(int minute) { return minute % 1440 >= 1080; }
inline bool tremble(int minute, bool near_) {
    if (minute % 1440 != 1427 || !near_ || restored() || book.glass == minute / 1440) return false;
    book.glass = minute / 1440;
    return true;
}
inline int umbrella() {
    for (int i = 0; i < 15; ++i) if ((stage.umbrellas & ~book.returned) & (1u << i)) return i;
    return -1;
}
inline int return_one() {
    const int i = umbrella();
    if (i >= 0) book.returned |= uint16_t(1u << i);
    return i;
}
inline int signalman() {
    if (restored()) return Back;
    if (stage.leaves) return Listen;
    if (!book.knows()) return Silent;
    if (book.key) return ListenAgain;
    book.key = 1;
    return Key;
}
inline bool visiting(bool platform) {
    if (!restored()) return false;
    if (book.visit == 1 && !platform) book.visit = 2;
    if (!book.visit && platform) book.visit = 1;
    return book.visit == 1;
}
// Two voices, in order. A negative line leaves the floor to ordinary talk.
struct Talk { int first = -1, reply = -1; bool reverse = false; };
constexpr uint32_t firstStory = 0xF6234700u;
constexpr bool ours(uint32_t n) { return n >= firstStory && n < firstStory + 6; }
inline const wchar_t* word(int i, bool ko) { return ko ? words[i].ko : words[i].en; }
inline int line(uint32_t deed, uint8_t twist) {
    const int seed = int(deed-firstStory);
    if (seed >= 3 && twist >= 6) return CalmPress + (seed-3)*3 + twist%3;
    return seed*6 + twist%6;
}
inline uint64_t recording(int i) {
    switch (i) {
    case Cleaner: return 0xfe03592aeea7bf4aull;
    case Hear1: return 0xab5e0cea5c0b3046ull;
    case Hear2: return 0xab7e7a93e64521f8ull;
    case Hear3: return 0x46e53575be1167b4ull;
    case Hear4: return 0x6e6907f8e135bcb9ull;
    case Hear5: return 0xce47b6e1d247ffb2ull;
    case Drinker: return 0xad4441b73ed96426ull;
    case See1: return 0x5cf89d0eeeb16679ull;
    case See2: return 0x9c70adbe0ed5f6c6ull;
    case See3: return 0x57c16ca34e75b297ull;
    case See4: return 0xc851b90b9d2c8e3bull;
    case See5: return 0x7fa959269dc9b619ull;
    case Clerk: return 0x9c2585c989a5a694ull;
    case Clerk1: return 0xbb1dc7070c643f5eull;
    case Clerk2: return 0x9f253fbcaec73172ull;
    case Clerk3: return 0x40e393802340466eull;
    case Clerk4: return 0xc32ef8e3098fd3f3ull;
    case Clerk5: return 0x5aaf590eb3aaf359ull;
    case Report: return 0xeadd8b6160193f17ull;
    case Report1: return 0xc7414cda9d0f9b27ull;
    case Report2: return 0x1a401b189b18337aull;
    case Report3: return 0x1d70f216fa83706aull;
    case Report4: return 0xd2a07c077e84aa11ull;
    case Report5: return 0x9a4ac70fc8282db6ull;
    case Flower: return 0x134f4518ba535fd1ull;
    case Flower1: return 0x7ed26893d34bc53bull;
    case Flower2: return 0x3da60a6e2f4e4e60ull;
    case Flower3: return 0xc744fc27b3c04b8aull;
    case Flower4: return 0xe67d8dfa6f9485b3ull;
    case Flower5: return 0xaeb15faf8d8e9ce4ull;
    case Fable: return 0x54ac07c873c6a8ddull;
    case Fable1: return 0x039666eb6f683854ull;
    case Fable2: return 0x58065ca6a79a8904ull;
    case Fable3: return 0x0fa401707518aa54ull;
    case Fable4: return 0x343c7a83aa4f6e36ull;
    case Fable5: return 0xdf5c7c58e066b86cull;
    case ReplyHear: return 0x95db57fa65a79b2dull;
    case ReplySee: return 0xbcdd6589eb321485ull;
    case ReplyClerk: return 0x6a32674f9b38e52aull;
    case ReplyReport: return 0x2d34928c7f0fa13full;
    case ReplyFlower: return 0xdc1aecf30bb68b0dull;
    case ReplyFable: return 0xe1862d1ff35f1b9aull;
    case CalmPress: return 0xc80e539829c16259ull;
    case CalmPress2: return 0x91ed821c49688ec8ull;
    case CalmPress3: return 0xd010e81e32cdc244ull;
    case CalmGate: return 0xdddc3acef4540d68ull;
    case CalmGate2: return 0xa7726e96a9e33f79ull;
    case CalmGate3: return 0xb5d3c75a4733c2c0ull;
    case CalmHome: return 0xe94132f2903213e1ull;
    case CalmHome2: return 0x5422f7c12c435272ull;
    case CalmHome3: return 0x15ea9c5be5c5a1deull;
    case NeverHeard: return 0xdf3ae07bfe502e84ull;
    case Lantern: return 0xc4254cce09d4e9e5ull;
    case Boots: return 0xe59b93691040d499ull;
    case Soot: return 0xd7a41001b987f03dull;
    case Question: return 0x5ba5e1f519f85d13ull;
    case Another: return 0x641ae9a22a8cc611ull;
    case Key: return 0x0fad85a37460c119ull;
    case Key2: return 0xf585d9148107a0f1ull;
    case Key3: return 0x2a48ee8ab2e59fb4ull;
    case Listen: return 0x3bddcb0d158abb6eull;
    case Listen2: return 0x359e081991e77cfaull;
    case ListenAgain: return 0x0f635cadf9c27aebull;
    case Back: return 0x343b3bc378191e61ull;
    case Desk: return 0xcc79670e5dbce85aull;
    case Editor: return 0x037fc33bdb3e0e8bull;
    case U1_0: return 0xd1e58f89d15657c7ull;
    case U1_1: return 0x33394e64202c0a29ull;
    case U1_2: return 0xc86bb5e46c1d8593ull;
    case U2_0: return 0x91dcecb618cb1baaull;
    case U2_1: return 0xe8771334b6064fccull;
    case U2_2: return 0x3766f16140493f41ull;
    case U3_0: return 0x8b1fc32f367bcea6ull;
    case U3_1: return 0x51a57db698798e37ull;
    case U3_2: return 0x2e625f83ee40e09eull;
    case U4_0: return 0xadb6bbeedb6cea5aull;
    case U4_1: return 0xeb4513e1ad2a4b17ull;
    case U4_2: return 0x2949af0cce49c162ull;
    case U5_0: return 0xbeef6eee32ece72eull;
    case U5_1: return 0xe6fc16a8ca5520baull;
    case U5_2: return 0xa2837d447be55d43ull;
    case U6_0: return 0x2cea80267ff46682ull;
    case U6_1: return 0x77b84e1fbb4def80ull;
    case U6_2: return 0x999b76236691bfb6ull;
    case U7_0: return 0xf0fde01895b80fb2ull;
    case U7_1: return 0x713b1c25108ad8b7ull;
    case U7_2: return 0xdc55db56854debd7ull;
    case U8_0: return 0x02839be81e0f44b7ull;
    case U8_1: return 0x80e6ac8c638b53d7ull;
    case U8_2: return 0xb03646846ae58340ull;
    case U9_0: return 0xed01eca38096a9d2ull;
    case U9_1: return 0x098cca9b8d054eb0ull;
    case U9_2: return 0x84e2f78e5fbdaf5eull;
    case U10_0: return 0x2eb791d4d7c4b623ull;
    case U10_1: return 0x4a38f39c62916473ull;
    case U10_2: return 0x7b9e39291d0de01dull;
    case U11_0: return 0xd47bc90044ff2e59ull;
    case U11_1: return 0x2f36c1a7e43e41fcull;
    case U11_2: return 0xfe4382216b4fd293ull;
    case U12_0: return 0xd173ae83147ad468ull;
    case U12_1: return 0x0316099c0e672fe6ull;
    case U12_2: return 0xd1679626132413fdull;
    case U13_0: return 0xf65c13148aadab00ull;
    case U13_1: return 0xe88c4bb6bb6d53a2ull;
    case U13_2: return 0x4647e57c1e8701efull;
    case U14_0: return 0x7ea1d7700587c093ull;
    case U14_1: return 0xc9b269cf39ac36bcull;
    case U14_2: return 0xd708921453e75c11ull;
    case U15_0: return 0xaa8fac44f22ba759ull;
    case U15_1: return 0x0b3f588ff9be69acull;
    case U15_2: return 0x327e7bbcb71c5ba7ull;
    default: return 0;
    }
}
uint32_t owner(int seed);
bool station(float x, float z);
Talk exchange(uint32_t a, uint32_t b, int minute, bool near_, const wchar_t* question);
int passing(uint32_t who, int minute);
} }
