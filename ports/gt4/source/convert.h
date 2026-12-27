#pragma once
#include <string>
namespace gt4r { class Disc; }
void convert_course(gt4r::Disc& disc, const std::string& name, const std::string& dir, int top); // top – наибольшая сторона текстуры
void convert_car(gt4r::Disc& disc, const std::string& label, const std::string& dir, int top);
void write_car_sound(gt4r::Disc& disc, const std::string& dir, const std::string& label);
void write_music(gt4r::Disc& disc, const std::string& dir, int songs);
void write_data(gt4r::Disc& disc, const std::string& dir); // gt4.dat
