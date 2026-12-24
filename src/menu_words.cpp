// See menu_words.h.
#include <string>
#include <unordered_map>
#include <vector>

#include "menu_words.h"

namespace trmod {
namespace {
struct Word { const wchar_t* was; const wchar_t* en; const wchar_t* ko; };
const Word kWords[] = {
#include "menu_words.inl"
};
// "12 of 16 on" -> "# of # on", and the numbers.
std::wstring shape(const std::wstring& s, std::vector<std::wstring>* numbers) {
    std::wstring out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] < L'0' || s[i] > L'9') { out += s[i++]; continue; }
        size_t e = i;
        while (e < s.size() && ((s[e] >= L'0' && s[e] <= L'9') || (s[e] == L'.' && e + 1 < s.size() && s[e + 1] >= L'0' && s[e + 1] <= L'9'))) ++e;
        if (numbers) numbers->push_back(s.substr(i, e - i));
        out += L'#';
        i = e;
    }
    return out;
}
}  // namespace

const wchar_t* menu_word(const wchar_t* s, bool ko) {
    static const auto* const whole = [] {
        auto* m = new std::unordered_map<std::wstring, const Word*>();
        for (const Word& w : kWords) (*m)[w.was] = &w;
        return m;
    }();
    static const auto* const shapes = [] {
        auto* m = new std::unordered_map<std::wstring, const Word*>();
        for (const Word& w : kWords) if (wcschr(w.was, L'#')) (*m)[w.was] = &w;
        return m;
    }();
    if (!s || !*s) return s;
    const auto is = whole->find(s);
    if (is != whole->end()) return ko ? is->second->ko : is->second->en ? is->second->en : s;
    thread_local std::wstring kept[64];
    thread_local unsigned turn = 0;
    for (const Word& q : kWords) {                    // "Not found: *": the rest of it stays as it is
        const wchar_t* const star = wcschr(q.was, L'*');
        if (!star || wcsncmp(s, q.was, size_t(star - q.was)) != 0) continue;
        const size_t n = wcslen(s), head = size_t(star - q.was), tail = wcslen(star + 1);
        if (n < head + tail || wcscmp(s + n - tail, star + 1) != 0) continue;
        const wchar_t* const to = ko ? q.ko : q.en ? q.en : q.was;
        const wchar_t* const hole = wcschr(to, L'*');
        std::wstring middle(s + head, n - head - tail);
        middle = menu_word(middle.c_str(), ko);
        std::wstring& out = kept[turn++ % 64];
        out = hole ? std::wstring(to, hole) + middle + (hole + 1) : std::wstring(to);
        return out.c_str();
    }
    std::vector<std::wstring> numbers;
    const auto at = shapes->find(shape(s, &numbers));
    if (at == shapes->end() || (!ko && !at->second->en)) return s;
    std::wstring& out = kept[turn++ % 64];
    out.clear();
    size_t n = 0;
    for (const wchar_t* c = ko ? at->second->ko : at->second->en; *c; ++c) {
        if (*c == L'#' && c[1] >= L'1' && c[1] <= L'9') {          // "#2": the second of them
            const size_t k = size_t(*++c - L'1');
            out += k < numbers.size() ? numbers[k] : L"?";
        } else if (*c == L'#') out += n < numbers.size() ? numbers[n++] : L"?";
        else out += *c;
    }
    return out.c_str();
}
}  // namespace trmod
