// Pitch numbers above the square's. One key owner, the same purse and health rules.
const Good souvenirs[] = {
    {20, 22, L"Buy tea, 20p", L"\ucc28 \ud55c \uc794 \uc0ac\uae30, 20\ud39c\uc2a4", L"Strong enough to stand a spoon in.", L"\uc21f\uac00\ub77d\uc774 \uc124 \ub9cc\ud07c \uc9c4\ud558\ub2e4."},
    {15, 12, L"Buy a stick of rock, 15p", L"\ub9c9\ub300\uc0ac\ud0d5 \uc0ac\uae30, 15\ud39c\uc2a4", L"KINGSMERE goes all the way through.", L"\ub05d\uae4c\uc9c0 \ud0b9\uc2a4\ubbf8\uc5b4 \uae00\uc790\uac00 \ubc15\ud600 \uc788\ub2e4."},
    {40, 48, L"Buy chips, 40p", L"\uac10\uc790\ud280\uae40 \uc0ac\uae30, 40\ud39c\uc2a4", L"Vinegar first. Mind the gull.", L"\uc2dd\ucd08\ubd80\ud130. \uac08\ub9e4\uae30 \uc870\uc2ec."},
    {35, 30, L"Buy a vanilla cone, 35p", L"\ubc14\ub2d0\ub77c\ucf58 \uc0ac\uae30, 35\ud39c\uc2a4", L"Melts faster than she can eat it.", L"\uba39\ub294 \uc18d\ub3c4\ubcf4\ub2e4 \ube68\ub9ac \ub179\ub294\ub2e4."},
    {10, 0, L"Buy a postcard, 10p", L"\uc5fd\uc11c \uc0ac\uae30, 10\ud39c\uc2a4", L"The same view, in better weather.", L"\uac19\uc740 \ud48d\uacbd\uc5d0 \ub0a0\uc528\ub9cc \ub354 \uc88b\ub2e4."},
    {25, 25, L"Buy cocoa, 25p", L"\ucf54\ucf54\uc544 \uc0ac\uae30, 25\ud39c\uc2a4", L"Warm fingers at last.", L"\uc774\uc81c\uc57c \uc190\ub05d\uc774 \ub530\ub73b\ud558\ub2e4."},
    {20, 18, L"Buy butter fudge, 20p", L"\ubc84\ud130 \ud37c\uc9c0 \uc0ac\uae30, 20\ud39c\uc2a4", L"Two squares stuck together. A bargain.", L"\ub450 \uc870\uac01\uc774 \ubd99\uc5b4 \uc788\ub2e4. \ud6a1\uc7ac\ub2e4."},
    {15, 0, L"Buy a shell, 15p", L"\uc870\uac1c\uaecd\ub370\uae30 \uc0ac\uae30, 15\ud39c\uc2a4", L"She can hear the sea without it.", L"\uadc0\uc5d0 \ub300\uc9c0 \uc54a\uc544\ub3c4 \ubc14\ub2e4 \uc18c\ub9ac\uac00 \ub09c\ub2e4."},
    {10, 0, L"Buy a slide badge, 10p", L"\ubbf8\ub044\ub7fc\ud2c0 \ubc30\uc9c0 \uc0ac\uae30, 10\ud39c\uc2a4", L"A tiny tower on a safety pin.", L"\uc637\ud540\uc5d0 \ub2ec\ub9b0 \uc791\uc740 \ud0d1."},
    {20, 0, L"Buy a paper horse, 20p", L"\uc885\uc774 \ub9d0 \uc0ac\uae30, 20\ud39c\uc2a4", L"A chestnut with a gold saddle.", L"\uae08\ube5b \uc548\uc7a5\uc744 \uc5b9\uc740 \ubc24\uc0c9 \ub9d0."},
    {25, 0, L"Buy a wheel pin, 25p", L"\ub300\uad00\ub78c\ucc28 \ud540 \uc0ac\uae30, 25\ud39c\uc2a4", L"The little wheel turns too.", L"\uc791\uc740 \ubc14\ud034\ub3c4 \ub3cc\uc544\uac04\ub2e4."},
    {10, 0, L"Buy a brass token, 10p", L"\ud669\ub3d9 \ud1a0\ud070 \uc0ac\uae30, 10\ud39c\uc2a4", L"Heads on both sides.", L"\uc591\ucabd \ub2e4 \uc55e\uba74\uc774\ub2e4."},
    {10, 0, L"Buy a fortune, 10p", L"\uc6b4\uc138 \ucabd\uc9c0 \uc0ac\uae30, 10\ud39c\uc2a4", L"A long journey by water, apparently.", L"\ubb3c\uae38\uc744 \ub530\ub77c \uba3c \uc5ec\ud589\uc744 \ub5a0\ub0a0 \ud314\uc790\ub780\ub2e4."}
};
const Good& goods(int pitch, Trade trade) {
    return pitch>=64 && pitch<77 ? souvenirs[pitch-64] : kGood[trade];
}
