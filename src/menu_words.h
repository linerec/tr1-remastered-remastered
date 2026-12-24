// The menus' words: a shorter English for what the sources say at length, and Korean (tools/menu_words.txt).
#pragma once
namespace trmod {
// s as the menu shows it. Numbers in it keep their places. s itself when the table does not have it. The result stays
// good until the same thread has asked for sixty others.
const wchar_t* menu_word(const wchar_t* s, bool korean);
}
