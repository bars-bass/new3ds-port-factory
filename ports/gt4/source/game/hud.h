#pragma once
#include "race.h"
#include "../g4m.h"
#include <citro2d.h>
void hud_init();
void hud_exit();
void hud_frame();                                          // раз в кадр, до надписей
enum { LEFT = 0, CENTER = C2D_AlignCenter, RIGHT = C2D_AlignRight };
void text(float x, float y, float size, u32 color, int align, const char* fmt, ...); // size – высота строки в точках
void box(float x, float y, float w, float h, u32 color);
std::string time_text(double t);
constexpr u32 kWhite = 0xFFFFFFFF, kGray = 0xFFA8A8A8, kRed = 0xFF3040F0, kYellow = 0xFF30D0FF, kPanel = 0xA0100C08, kBlue = 0xFFE08030;
struct HudInfo { int laps; bool paused, autopilot, automatic; float red_line, rev_limit; };
void hud_top(const RaceView& v, const HudInfo& h);
void hud_bottom(const RaceView& v, const G4Head& course, const std::vector<std::string>& names, double record, const char* debug);
