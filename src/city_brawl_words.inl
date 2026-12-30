// Whole utterances. In particular, never punish a quotation, a question, a
// negation, or a report of what somebody called her.
Choice words(const wchar_t* line) {
    if (!line) return Nothing;
    std::wstring s;
    for (; *line; ++line) {
        wchar_t c = *line;
        if (c == L'?' || c == L'\uff1f' || c == L'"' || c == L'\u201c' || c == L'\u201d') return Nothing;
        if (c == L'\u2019') c = L'\'';
        if (c <= 32 || c == L'!' || c == L'.' || c == L',' || c == L'\uff01' || c == L'\u3002') {
            if (!s.empty() && s.back() != L' ') s += L' ';
        } else s += c >= L'A' && c <= L'Z' ? wchar_t(c + 32) : c;
    }
    if (!s.empty() && s.back() == L' ') s.pop_back();
    for (const auto* t : {L"thanks",L"thank you",L"thank you so much",L"that's very kind of you",L"you're a star",L"you're lovely",
                          L"you're very kind",L"i like you",L"you look lovely",L"good of you",L"i appreciate it",L"you made my day",
                          L"\uace0\ub9c8\uc6cc",L"\uace0\ub9c8\uc6cc\uc694",L"\uac10\uc0ac\ud569\ub2c8\ub2e4",L"\uc815\ub9d0 \uace0\ub9c8\uc6cc\uc694",L"\uc815\ub9d0 \uce5c\uc808\ud558\uc2dc\ub124\uc694",L"\uba4b\uc838\uc694",L"\uc88b\uc544\ud574\uc694",L"\ucc38 \uc88b\uc740 \ubd84\uc774\uc138\uc694"})
        if (s == t) return Kind;
    for (const auto* t : {L"sorry",L"i'm sorry",L"i am sorry",L"i apologise",L"forgive me",L"\ubbf8\uc548\ud574",L"\ubbf8\uc548\ud574\uc694",L"\uc8c4\uc1a1\ud569\ub2c8\ub2e4",L"\uc0ac\uacfc\ud560\uac8c\uc694"})
        if (s == t) return Apology;
    for (const auto* t : {L"i'll hit you",L"i will hit you",L"i'll hurt you",L"i'll kill you",L"you're dead",L"i'll break your nose",
                          L"you'll regret this",L"\uc8fd\uc5ec \ubc84\ub9b4 \uac70\uc57c",L"\uc8fd\uc5ec\ubc84\ub9b4 \uac70\uc57c",L"\uac00\ub9cc \uc548 \ub46c",L"\ud55c \ub300 \ub9de\uc790",L"\ub108 \uc8fd\uc5b4",L"\ub54c\ub9b4 \uac70\uc57c"})
        if (s == t) return Threat;
    for (const auto* t : {L"shut up",L"get lost",L"piss off",L"sod off",L"get stuffed",L"go to hell",L"i hate you",L"you're pathetic",
                          L"you're an idiot",L"you are an idiot",L"what a fool you are",L"you're a fool",L"you're stupid",L"you are stupid",
                          L"\uaebc\uc838",L"\uaebc\uc838\ub77c",L"\ub2e5\uccd0",L"\ub2e5\uccd0\ub77c",L"\uc785 \ub2e5\uccd0",L"\uc800\ub9ac \uaebc\uc838",L"\ub108 \ubc14\ubcf4\uc57c",L"\ub10c \ubc14\ubcf4\uc57c",L"\ub10c \uba4d\uccad\uc774\uc57c",L"\uc7ac\uc218 \uc5c6\uc5b4",L"\uaf34 \ubcf4\uae30 \uc2eb\uc5b4"})
        if (s == t) return Insult;
    if (s.compare(0,4,L"you ") == 0) s.erase(0,4);
    else if (s.compare(0,2,L"\uc57c ") == 0 || s.compare(0,2,L"\uc774 ") == 0) s.erase(0,2);
    for (const auto* t : {L"idiot",L"fool",L"moron",L"stupid",L"imbecile",L"loser",L"liar",L"prat",L"jerk",L"twit",L"git",L"clown",L"coward",
                          L"stupid fool",L"stupid idiot",L"bloody idiot",L"useless idiot",L"stupid git",L"muppet",
                          L"\ubc14\ubcf4",L"\ubc14\ubcf4\uc57c",L"\uba4d\uccad\uc774",L"\uba4d\uccad\uc544",L"\uba4d\uccad\uc774\uc57c",L"\uc5bc\uac04\uc774",L"\uc5bc\uac04\uc544",L"\ud55c\uc2ec\ud574",L"\uac81\uc7c1\uc774",L"\uac81\uc7c1\uc774\uc57c",L"\ud55c\uc2ec\ud55c \ub188",L"\uac70\uc9d3\ub9d0\uc7c1\uc774"})
        if (s == t) return Insult;
    return Nothing;
}
const wchar_t* label(Choice k, bool ko) {
    static const wchar_t* en[] = {L"Back",L"You've made my day.",L"Shake hands",L"Offer your arm",L"Offer a hug",L"Hold out your hand",L"Ask for a kiss on the cheek",
                                  L"You idiot.",L"I'll break your nose.",L"Shove",L"Slap",L"I'm sorry.",L"Very clever."};
    static const wchar_t* kr[] = {L"\ub4a4\ub85c",L"\ub355\ubd84\uc5d0 \uae30\ubd84\uc774 \uc88b\uc544\uc84c\uc5b4\uc694.",L"\uc545\uc218 \uccad\ud558\uae30",L"\ud314\uc9f1 \ub07c\uc790\uace0 \ud558\uae30",L"\uc548\uc544 \uc918\ub3c4 \ub418\ub294\uc9c0 \ubb3b\uae30",L"\uc190 \ub0b4\ubc00\uae30",L"\ubcfc\uc5d0 \ubf40\ubf40\ud574 \ub2ec\ub77c\uace0 \ud558\uae30",
                                  L"\uc774 \uba4d\uccad\uc544.",L"\ucf54\ubf08\ub97c \ubd80\ub7ec\ub728\ub9b4 \uac70\uc57c.",L"\ubc00\uce58\uae30",L"\ubea8 \ub54c\ub9ac\uae30",L"\ubbf8\uc548\ud574\uc694.",L"\ucc38 \uc798\ub0ac\ub124."};
    return (ko ? kr : en)[k];
}
