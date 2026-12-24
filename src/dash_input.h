// Keep the old INI intact. A literal V was the shipped default, 0x56 is an explicit V.
#pragma once
#include <cwchar>

namespace trmod {
namespace dash_input {

inline bool old_default(const wchar_t* name) {
    return (name[0] == L'V' || name[0] == L'v') && !name[1];
}

// When Walk also uses Shift the game reports a single bit for both keys.
// Only the left one lends that bit to a forward run. Preserve precision walking,
// in particular the player's other Walk binding, sidesteps and backward steps.
inline bool borrow_walk(bool shift_binding, bool left, bool right, bool walk_on_shift, bool forward) {
    return shift_binding && left && !right && walk_on_shift && forward;
}

}  // namespace dash_input
}  // namespace trmod
