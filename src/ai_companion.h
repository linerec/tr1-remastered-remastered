// The AI panel's plain logic (ai_panel.cpp; test/ai_panel_test.cpp): the services the Home companion can use, the
// command line that starts it for one, a saved key as the panel shows it, and the companion's --check lines.
// Header only, nothing of Windows but wide strings.
#pragma once
#include <cwchar>
#include <string>

namespace trmod { namespace aicomp {

struct Service {
    const wchar_t* label;      // as the panel shows it
    const wchar_t* provider;   // world.py --provider (null: --demo, the built-in lines)
    bool model;                // a model name may be typed (blank: the companion's own default)
    bool model_needed;         // ... and must be
    bool server;               // a server address
    const wchar_t* key_env;    // the variable the companion reads the key from (null: no key)
    const wchar_t* key_name;   // its name in the saved keys
    const wchar_t* server_default;
    const wchar_t* about;      // the Service row's description
};

constexpr int kServices = 8;
inline const Service& service(int i) {
    static const Service s[kServices] = {
        {L"Built-in lines (no AI)", nullptr, false, false, false, nullptr, nullptr, nullptr,
         L"The townsfolk speak lines written in advance. Nothing is sent anywhere and nothing costs anything."},
        {L"Auto: the first one ready", L"auto", false, false, false, nullptr, nullptr, nullptr,
         L"Tries, in order: a Claude API key, your own server, a Gemini key, a local model, Claude Code, Codex. "
         L"Check what is ready below shows which it would take."},
        {L"Claude (Claude Code login)", L"claude", true, false, false, nullptr, nullptr, nullptr,
         L"Uses your Claude subscription through Claude Code (installed and logged in). Counts against its limits; "
         L"extra usage, if you turned it on, may cost money."},
        {L"Claude API (key)", L"anthropic", true, false, false, L"ANTHROPIC_API_KEY", L"anthropic", nullptr,
         L"An Anthropic Console API key: each answer is billed to that account."},
        {L"Gemini (key)", L"gemini", true, false, false, L"GEMINI_API_KEY", L"gemini", nullptr,
         L"A Google AI Studio key (aistudio.google.com/apikey). On the free tier what you send may be used to improve "
         L"Google's products; a paid project is billed."},
        {L"Codex (ChatGPT login)", L"codex", true, false, false, nullptr, nullptr, nullptr,
         L"Uses your ChatGPT plan through the Codex CLI (installed and logged in)."},
        {L"Local model (Ollama, LM Studio)", L"local", true, true, true, nullptr, nullptr,
         L"http://127.0.0.1:11434/v1/chat/completions",
         L"A model running on this PC: nothing leaves it. Type the model's name as the server knows it."},
        {L"Other server (Chat Completions)", L"compatible", true, true, true, L"TRR_WORLD_KEY", L"compatible", nullptr,
         L"Any server that speaks the OpenAI Chat Completions format: its address, the model, and a key if it asks "
         L"for one."},
    };
    return s[i < 0 || i >= kServices ? 0 : i];
}

// What the companion is started with (after python -B -I -X utf8 world.py). Typed text may not hold a quote.
inline std::wstring quoted(const std::wstring& s) {
    std::wstring o = L"\"";
    for (wchar_t c : s)
        if (c != L'"') o += c;
    return o + L"\"";
}
inline std::wstring companion_args(int svc, const std::wstring& model, const std::wstring& server, int requests,
                                   int interval, bool background, int language) {
    const Service& s = service(svc);
    std::wstring a;
    if (!s.provider) a = L"--demo";
    else {
        a = L"--connect --provider ";
        a += s.provider;
        if (s.model && !model.empty()) a += L" --model " + quoted(model);
        if (s.server) {
            const std::wstring e = server.empty() && s.server_default ? s.server_default : server;
            if (!e.empty()) a += L" --endpoint " + quoted(e);
        }
    }
    wchar_t num[64];
    swprintf(num, 64, L" --requests %d --interval %d", requests < 0 ? 0 : requests, interval < 1 ? 1 : interval);
    a += num;
    if (background && s.provider) a += L" --background";
    if (language == 1) a += L" --language en";
    if (language == 2) a += L" --language ko";
    return a;
}

// What is missing before the companion can start for the service ("" when nothing).
inline const wchar_t* missing(int svc, const std::wstring& model, const std::wstring& server) {
    const Service& s = service(svc);
    if (s.model_needed && model.empty()) return L"Type the model's name first";
    if (s.server && !s.server_default && server.empty()) return L"Type the server's address first";
    return L"";
}

// A saved key as shown: its last four characters only.
inline std::wstring masked(const std::wstring& key) {
    if (key.empty()) return L"";
    std::wstring o = L"\u2022\u2022\u2022\u2022";
    o += key.size() > 8 ? key.substr(key.size() - 4) : std::wstring();
    return o;
}

// A key or an address as typed or pasted: no spaces or line breaks round it (a pasted key often ends with one).
inline std::wstring trimmed(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

// One line of world.py --check: "ready  anthropic  Claude API    ANTHROPIC_API_KEY is set" (or "-      ..."); the
// last one is "auto would use: ...". False for anything else.
struct CheckLine {
    bool ready = false, verdict = false;   // verdict: the "auto would use" line
    std::wstring kind, label, why;
};
inline bool parse_check(const std::wstring& line, CheckLine* out) {
    *out = CheckLine{};
    const std::wstring auto_tag = L"auto would use: ";
    if (line.compare(0, auto_tag.size(), auto_tag) == 0) {
        out->verdict = true;
        out->why = line.substr(auto_tag.size());
        return true;
    }
    if (line.size() < 7 + 11 + 14) return false;
    if (line.compare(0, 7, L"ready  ") == 0) out->ready = true;
    else if (line.compare(0, 7, L"-      ") != 0) return false;
    out->kind = trimmed(line.substr(7, 11));
    out->label = trimmed(line.substr(18, 14));
    out->why = trimmed(line.substr(32));
    return !out->kind.empty();
}

} }
