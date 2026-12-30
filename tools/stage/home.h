// Lara's Home as the ground of a film, for the stage server: the level's own rooms and things as the browser's viewer draws them
// (laras_home/look), its floors for marks without a height. The file is pack.py's.
#pragma once
#include <string>
#include "../../src/city_gl.h"

namespace stage {
bool home_open(const std::wstring& folder, const std::wstring& game, trmod::city::Loader gl, std::string& why);
void home_draw(const trmod::city::View& v, double seconds);
void props_open(const std::wstring& data, trmod::city::Loader gl);              // props.cpp: the study's desk and telephone, by the game's own file
void props_draw(const trmod::city::View& v);
bool home_light(double x, double y, double z, float (*cube)[4]);    // six sides as the game lights her there: +x -x +y -y +z -z, y down, linear
bool home_floor(double x, double y, double z, float* height);    // level units; the floor under a place a little over it
}
