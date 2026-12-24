// Home's own cars as something to stand on: the upper side of an object's meshes, read from GYM.PHD as the engine loads it.
#pragma once
#include "deck.h"

namespace trmod {
// The deck of an object of that level file, y up and x to its left as the city's cars have it; null when the file or the object is not to be had.
// The file is read once, at the first question. Control thread.
const Deck* home_deck(const wchar_t* phd, int object);
void home_decks_forget();                                  // the level has gone
}
