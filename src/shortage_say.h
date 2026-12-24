// The sentence for the player when something is left out (shortage.h). Control thread, once a tick.
#pragma once
#include "shortage.h"

namespace trmod { namespace shortage {
// The next one, null: none now. ms: any clock. The gravest first; each twice, a minute between.
inline const wchar_t* say(bool korean, uint64_t ms) {
    static const wchar_t* const kSay[Lines][2] = {     // UI's words
        {L"There isn't enough memory for Kingsmere. Close other programs and start the game again.",
         L"\uba54\ubaa8\ub9ac\uac00 \ubaa8\uc790\ub77c \ud0b9\uc2a4\ubbf8\uc5b4\ub97c \uc5f4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \ub2e4\ub978 \ud504\ub85c\uadf8\ub7a8\uc744 \ub2eb\uace0 \uac8c\uc784\uc744 \ub2e4\uc2dc \uc2dc\uc791\ud574 \uc8fc\uc138\uc694."},
        {L"Not enough memory: Kingsmere's streets stay empty this time.",
         L"\uba54\ubaa8\ub9ac\uac00 \ubaa8\uc790\ub77c \uc774\ubc88\uc5d0\ub294 \ud0b9\uc2a4\ubbf8\uc5b4 \uac70\ub9ac\uac00 \ube44\uc5b4 \uc788\uc2b5\ub2c8\ub2e4."},
        {L"Not enough memory: Kingsmere's doors stay shut this time.",
         L"\uba54\ubaa8\ub9ac\uac00 \ubaa8\uc790\ub77c \uc774\ubc88\uc5d0\ub294 \ud0b9\uc2a4\ubbf8\uc5b4\uc758 \uac74\ubb3c\uc5d0 \ub4e4\uc5b4\uac08 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4."},
        {L"Not enough memory: some of the picture or the sound is left out.",
         L"\uba54\ubaa8\ub9ac\uac00 \ubaa8\uc790\ub77c \ud654\uba74\uc774\ub098 \uc18c\ub9ac \uc77c\ubd80\uac00 \ube60\uc84c\uc2b5\ub2c8\ub2e4."},
        {L"Kingsmere stays shut: a file of the mod is damaged or missing. Please install the mod again.",
         L"\ubaa8\ub4dc \ud30c\uc77c\uc774 \uc190\uc0c1\ub418\uc5c8\uac70\ub098 \uc5c6\uc5b4\uc11c \ud0b9\uc2a4\ubbf8\uc5b4\ub97c \uc5f4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \ubaa8\ub4dc\ub97c \ub2e4\uc2dc \uc124\uce58\ud574 \uc8fc\uc138\uc694."},
        {L"A file of the mod is damaged or missing: part of Kingsmere is left out. Please install the mod again.",
         L"\ubaa8\ub4dc \ud30c\uc77c\uc774 \uc190\uc0c1\ub418\uc5c8\uac70\ub098 \uc5c6\uc5b4\uc11c \ud0b9\uc2a4\ubbf8\uc5b4 \uc77c\ubd80\uac00 \ube60\uc84c\uc2b5\ub2c8\ub2e4. \ubaa8\ub4dc\ub97c \ub2e4\uc2dc \uc124\uce58\ud574 \uc8fc\uc138\uc694."},
        {L"This graphics card cannot draw Kingsmere: it needs OpenGL 4.5. The road ends at the edge of the town.",
         L"\uc774 \uadf8\ub798\ud53d \uce74\ub4dc\ub85c\ub294 \ud0b9\uc2a4\ubbf8\uc5b4\ub97c \uadf8\ub9b4 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4(OpenGL 4.5 \ud544\uc694). \uae38\uc740 \uc2dc \uacbd\uacc4\uc5d0\uc11c \ub05d\ub0a9\ub2c8\ub2e4."}};
    static uint64_t at[Lines] = {}, last = 0;
    static uint8_t said[Lines] = {};
    const uint32_t wait = state().wait.load(std::memory_order_relaxed);
    if (!wait || (last && ms - last < 9000)) return nullptr;
    for (const int i : {NoCity, TownBroken, OldCard, NoFolk, NoRooms, PartBroken, SomePart}) {
        if (!(wait >> i & 1)) continue;
        if (said[i] < 2 && (!said[i] || ms - at[i] >= 60000)) {
            ++said[i];
            at[i] = last = ms;
            return kSay[i][korean];
        }
        if (i == NoCity || i == TownBroken || i == OldCard) return nullptr;                   // who has no town need not hear that its doors are shut
    }
    return nullptr;
}
inline const wchar_t* second_game(bool korean) {
    return korean ? L"\uac8c\uc784\uc774 \uc774\ubbf8 \uc2e4\ud589 \uc911\uc785\ub2c8\ub2e4. \uc774 \ucc3d\uc5d0\uc11c\ub294 \ud0b9\uc2a4\ubbf8\uc5b4\uc5d0\uc11c \ud55c \uc77c\uc774 \uc800\uc7a5\ub418\uc9c0 \uc54a\uc2b5\ub2c8\ub2e4."
                  : L"The game is already running. What you do in Kingsmere in this window is not saved.";
}
} }
