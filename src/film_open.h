// Which films the menu may play, and what a showing leaves behind. `trr.ini`, `[films]`: NAME.seen=1 is written when a film has been shown to
// its end in play; NAME.open=1, or open=1 for all of them, lets the menu play a film nobody has met yet. Neither says anything about `first`
// and `again`: whether she has been there in this life, only the stages know (film_hook.h). Nothing of the game here, so that a test can ask.
#pragma once

namespace trmod { namespace films {

inline bool may_watch(bool seen, bool open, bool all_open) { return seen || open || all_open; }

struct Leaves { bool flags, seen, turn; };      // the quests' flags; that it has been seen; which of its turns comes next
// What the menu plays is no part of the story: nobody has gone anywhere, and the place itself still has its film to show.
inline Leaves leaves(bool from_menu, bool to_its_end) { return {!from_menu, !from_menu && to_its_end, to_its_end}; }

} }
