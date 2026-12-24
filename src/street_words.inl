// Written by laras_home/city/minds.py words from world/townsfolk/minds_words.txt, street. city_trifle.cpp: what is said when she helps, and what the action key offers.
enum Key : uint8_t { K_pick_up, K_take_purse, K_give_back, K_give_coin, K_oh, K_thanks_bag, K_thanks_purse, K_thanks_coin, K_dry, K_dry_bye, Keys };
constexpr uint8_t kFirst[Keys + 1] = {0, 1, 2, 3, 4, 7, 10, 13, 15, 18, 20};
constexpr bool kUniform[Keys] = {false, false, false, false, false, false, false, false, false, false};        // formal whoever it is
const Two kSaid[] = {
    {L"Help pick it up", L"\uc8fc\uc6cc \uc8fc\uae30", nullptr},
    {L"Pick up the purse", L"\uc9c0\uac11 \uc90d\uae30", nullptr},
    {L"Give it back", L"\ub3cc\ub824\uc8fc\uae30", nullptr},
    {L"Put a pound in", L"1\ud30c\uc6b4\ub4dc \ub123\uae30", nullptr},
    {L"Oh, for goodness' sake.", L"\uc544\uc774\uace0, \uc774\ub7f0.", nullptr},
    {L"There go the oranges.", L"\uc624\ub80c\uc9c0 \ub2e4 \uad74\ub7ec\uac00\ub124.", nullptr},
    {L"Not again.", L"\ub610\uc57c.", nullptr},
    {L"That's very kind. Most people just step over it.", L"\uace0\ub9c8\uc6cc\uc694. \ub2e4\ub4e4 \uadf8\ub0e5 \ub118\uc5b4 \ub2e4\ub2c8\ub358\ub370.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \ub2e4\ub4e4 \uadf8\ub0e5 \ub118\uc5b4 \ub2e4\ub2c8\ub358\ub370."},
    {L"Bless you. Mind, that one's bruised.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \uc544, \uadf8\uac74 \uba4d\ub4e4\uc5c8\ub124\uc694.", nullptr},
    {L"Thank you. I'd have been here till Tuesday.", L"\uace0\ub9c8\uc6cc\uc694. \ud63c\uc790\uc600\uc73c\uba74 \ud654\uc694\uc77c\uae4c\uc9c0 \uc8fc\uc6e0\uc744 \uac70\uc608\uc694.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \ud63c\uc790\uc600\uc73c\uba74 \ud654\uc694\uc77c\uae4c\uc9c0 \uc8fc\uc6e0\uc744 \uac81\ub2c8\ub2e4."},
    {L"My purse! I never even noticed. How far have you run?", L"\ub0b4 \uc9c0\uac11! \ub5a8\uc5b4\ub728\ub9b0 \uc904\ub3c4 \ubab0\ub790\uc5b4\uc694. \uc5bc\ub9c8\ub098 \ub6f0\uc5b4\uc624\uc2e0 \uac70\uc608\uc694?", L"\ub0b4 \uc9c0\uac11! \ub5a8\uc5b4\ub728\ub9b0 \uc904\ub3c4 \ubab0\ub790\uc2b5\ub2c8\ub2e4. \uc5bc\ub9c8\ub098 \ub6f0\uc5b4\uc624\uc2e0 \uac81\ub2c8\uae4c?"},
    {L"Well, I never. And it's all still in it.", L"\uc138\uc0c1\uc5d0. \ub3c8\ub3c4 \uadf8\ub300\ub85c \uc788\ub124\uc694.", nullptr},
    {L"You are an honest woman. There's one in every town.", L"\uc815\uc9c1\ud55c \ubd84\uc774\uc2dc\ub124\uc694. \uc5b4\ub290 \ub3d9\ub124\uc5d0\ub098 \ud55c \uba85\uc740 \uc788\ub2e4\ub354\ub2c8.", nullptr},
    {L"Thank you, miss. Any requests? I know four.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \uc2e0\uccad\uace1 \uc788\uc73c\uc138\uc694? \ub124 \uace1 \ud560 \uc904 \uc555\ub2c8\ub2e4.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \uc2e0\uccad\uace1 \uc788\uc73c\uc2ed\ub2c8\uae4c? \ub124 \uace1 \ud560 \uc904 \uc555\ub2c8\ub2e4."},
    {L"Much obliged. That's the bus home.", L"\uace0\ub9d9\uc2b5\ub2c8\ub2e4. \uc9d1\uc5d0 \uac08 \ubc84\uc2a4\ube44\uac00 \ub410\ub124\uc694.", nullptr},
    {L"You'll catch your death, standing there.", L"\uadf8\ub7ec\uace0 \uc11c \uacc4\uc2dc\uba74 \uac10\uae30 \uac78\ub824\uc694.", L"\uadf8\ub7ec\uace0 \uc11c \uacc4\uc2dc\uba74 \uac10\uae30 \uac78\ub9bd\ub2c8\ub2e4."},
    {L"There's room for two under this.", L"\uc774 \uc6b0\uc0b0, \ub458\uc740 \ub4e4\uc5b4\uac00\uc694.", L"\uc774 \uc6b0\uc0b0, \ub458\uc740 \ub4e4\uc5b4\uac11\ub2c8\ub2e4."},
    {L"Lovely weather.", L"\ub0a0\uc528 \ucc38 \uc88b\ub124\uc694.", nullptr},
    {L"Well, I must get on. Keep dry.", L"\uadf8\ub7fc \uc800\ub294 \uac00 \ubcfc\uac8c\uc694. \ube44 \ub9de\uc9c0 \ub9c8\uc138\uc694.", L"\uadf8\ub7fc \uc800\ub294 \uac00 \ubcf4\uaca0\uc2b5\ub2c8\ub2e4. \ube44 \ub9de\uc9c0 \ub9c8\uc2ed\uc2dc\uc624."},
    {L"That's my bus. Mind how you go.", L"\ubc84\uc2a4\uac00 \uc654\ub124\uc694. \uc870\uc2ec\ud788 \uac00\uc138\uc694.", L"\ubc84\uc2a4\uac00 \uc654\ub124\uc694. \uc870\uc2ec\ud788 \uac00\uc2ed\uc2dc\uc624."},
};
