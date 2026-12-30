#include "region_book.h"

#include <cstring>

namespace trmod { namespace regions {
namespace {
constexpr char k_mark[8] = {'T', 'R', 'R', 'B', 'O', 'O', 'K', '1'};
constexpr uint32_t k_longest = 30u * 3600 * 200;                     // a time longer than that is no time
int bits(uint32_t v) { int n = 0; for (; v; v &= v - 1) ++n; return n; }
}

int secrets_of(int region) {
    int n = 0;
    if (region >= 0 && region < kRegions) for (const uint8_t s : k_regions[region].secrets) n += s;
    return n;
}

Sum add(int region, const Level* levels) {
    Sum s;
    if (region < 0 || region >= kRegions || !levels) return s;
    s.whole = true;
    uint32_t kills = 0;
    for (int l = 0; l < levels_of(region); ++l, ++levels) {
        if (!levels->ticks || levels->ticks > k_longest) s.whole = false;
        else s.ticks += levels->ticks;
        kills += levels->kills;
        const int found = bits(levels->secrets & 0xFFFF);
        const int all = k_regions[region].secrets[l];
        s.secrets = static_cast<uint16_t>(s.secrets + (found < all ? found : all));
    }
    s.kills = static_cast<uint16_t>(kills > 9999 ? 9999 : kills);
    return s;
}

int enter(Book& book, int region, const Sum& sum) {
    if (region < 0 || region >= kRegions || !sum.whole) return 0;
    Best& b = book.best[region];
    int news = 0;
    if (!b.times) news |= First;
    if (!b.ticks || sum.ticks < b.ticks) { b.ticks = sum.ticks; news |= Fastest; }
    if (sum.secrets > b.secrets) { b.secrets = sum.secrets; news |= MostSecrets; }
    if (b.times < 0xFFFF) ++b.times;
    return news;
}

std::vector<uint8_t> write(const Book& book) {
    std::vector<uint8_t> out(sizeof k_mark + sizeof book.best);
    memcpy(out.data(), k_mark, sizeof k_mark);
    memcpy(out.data() + sizeof k_mark, book.best, sizeof book.best);
    return out;
}
bool read(const std::vector<uint8_t>& bytes, Book* book) {
    if (bytes.size() != sizeof k_mark + sizeof book->best || memcmp(bytes.data(), k_mark, sizeof k_mark)) return false;
    Book b;
    memcpy(b.best, bytes.data() + sizeof k_mark, sizeof b.best);
    for (const Best& e : b.best) if (e.ticks > k_longest || e.secrets > 99) return false;
    *book = b;
    return true;
}

std::wstring clock(uint32_t ticks, bool ko) {
    const uint32_t s = ticks / 30, h = s / 3600, m = s / 60 % 60;
    if (h) return std::to_wstring(h) + (ko ? L"\uc2dc\uac04 " : L" h ") + std::to_wstring(m) + (ko ? L"\ubd84" : L" min");
    return std::to_wstring(m) + (ko ? L"\ubd84 " : L" min ") + std::to_wstring(s % 60) + (ko ? L"\ucd08" : L" s");
}

std::wstring best_line(int region, const Best& best, bool ko) {
    if (region < 0 || region >= kRegions || !best.times) return {};
    const Region& r = k_regions[region];
    const std::wstring found = std::to_wstring(best.secrets) + L"/" + std::to_wstring(secrets_of(region)), times = std::to_wstring(best.times);
    if (ko) return std::wstring(r.ko) + L": \uac00\uc7a5 \ube60\ub978 \uae30\ub85d " + clock(best.ticks, ko) + L", \ube44\ubc00 " + found + L", " + times + L"\ubc88 \ub2e4\ub140\uc634.";
    return std::wstring(r.en) + L": fastest " + clock(best.ticks, ko) + L", secrets " + found + (best.times == 1 ? L", once there and back." : L", " + times + L" times there and back.");
}

std::wstring line(int region, const Sum& sum, const Best& before, int news, bool ko) {
    if (region < 0 || region >= kRegions || !sum.whole) return {};
    const Region& r = k_regions[region];
    std::wstring t = ko ? r.ko : r.en;
    t += L": " + clock(sum.ticks, ko) + (ko ? L", \ube44\ubc00 " : L", secrets ") + std::to_wstring(sum.secrets) + L"/" + std::to_wstring(secrets_of(region)) + L". ";
    if (news & First) t += ko ? L"\uccab \uae30\ub85d\uc785\ub2c8\ub2e4." : L"The first entry in the book.";
    else if (news & Fastest) t += (ko ? L"\uac00\uc7a5 \ube60\ub978 \uae30\ub85d\uc785\ub2c8\ub2e4. \uc774\uc804 \uae30\ub85d: " : L"Your fastest yet. Before: ") + clock(before.ticks, ko) + L".";
    else {
        t += (ko ? L"\uac00\uc7a5 \ube60\ub978 \uae30\ub85d: " : L"Your fastest: ") + clock(before.ticks, ko) + L".";
        if (news & MostSecrets) t += ko ? L" \ube44\ubc00\uc740 \uac00\uc7a5 \ub9ce\uc774 \ucc3e\uc558\uc2b5\ub2c8\ub2e4." : L" More secrets than ever.";
    }
    return t;
}

} }
