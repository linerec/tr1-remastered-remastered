// The paper is typeset off the control thread. Send it just the fact of the performance.
#pragma once
#include <atomic>
namespace trmod { namespace shen_news {
inline std::atomic<bool> played{false};
inline const wchar_t* notice(bool ko) {
    return ko ? L"\ud30c\ube4c\ub9ac\uc628 \uc54c\ub9bc. \uc9c0\ubd95 \uc704\uc758 \ub450 \uc2e0\uc0ac\ub294 \uadf8\ub9bc\uc790\uadf9 \ucd9c\uc5f0\uc9c4\uc774 \uc544\ub2d9\ub2c8\ub2e4. \ub450 \ubd84 \uc911 \uc5b4\ub290 \ubd84\ub3c4 \ucd9c\uc5f0\ub8cc\ub97c \uccad\uad6c\ud558\uc9c0 \ub9c8\uc2ed\uc2dc\uc624."
              : L"PAVILION. The two gentlemen on the roofs were not in the shadow play. Neither is entitled to a share of the takings.";
}
inline const wchar_t* gossip(bool second, bool ko) {
    if (second) return ko ? L"\ud669\uc81c\ubcf4\ub2e4 \uc6a9\uc774 \ubc15\uc218\ub97c \ub354 \ubc1b\uc558\uc8e0. \uc9c0\ubd95\uc5d0\uc11c \uaf3c\uc9dd \ubabb \ud558\ub358 \uc591\ubc18\ub3c4\uc694." : L"The dragon got a bigger hand than the Emperor. So did the chap who got stuck on the roof.";
    return ko ? L"\ubd88\uc774 \uaebc\uc9c8 \ub54c \ubc15\uc218\ub97c \ucce4\uc5b4\uc694. \uc9c0\ubd95 \uc704 \ub450 \uc0ac\ub78c\ub3c4 \ubc30\uc6b0\uc778 \uc904 \uc54c\uace0\uc694." : L"I clapped when the lamp went out. I thought the two on the roof were in it.";
}
} }
