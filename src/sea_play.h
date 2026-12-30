// The thing in the fog, for the talk, the action key and her list (sea_play.inl, in city_mind_play.cpp). Control thread; x and z of the level.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace trmod { namespace seaplay {
bool overheard(uint32_t a, uint32_t b, float x, float z, bool ko, std::vector<std::pair<uint32_t, std::wstring>>& pages);      // two by the water: they speak of it
bool may_ask(uint32_t who);                                 // she has heard of it, and he is grown up
std::wstring question(bool ko);
std::wstring answer(uint32_t who, float x, float z, const std::wstring& text, bool ko);         // "": it was not that question
std::string tag(uint32_t who, float x, float z);            // for a model that speaks for him, one of dialogue::Word::tags
void words_of(uint32_t who, const std::wstring& words);     // what he has said of his own accord
int list(wchar_t (*row)[96], int room, bool ko);
void call(int spot, int course);                            // from the cheats: before light, and it comes as soon as she stands there. Her story stays as it was
} }
