// How long the glass takes to draw, at double size: whole, and while water moves.
#include <chrono>
#include <cstdio>
#include "../src/glass.hpp"
using namespace ullage;
int main() { Picture bg; bg.w = 2000, bg.h = 1360; bg.px.assign(size_t(bg.w * bg.h), 0xffF4C430); for (size_t i = 0; i < bg.px.size(); ++i) if (i / 90 % 3 == 0) bg.px[i] = 0xff14306B; Glass g; g.x = 860, g.table = 1140, g.height = 920; Canvas c; auto t = [] { return std::chrono::steady_clock::now(); }; auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
    g.level = .5f; auto a = t(); draw(g, bg, c, 1); auto b = t(); printf("whole glass, one thread: %.0f ms\n", ms(b - a)); g.stream = .75f; a = t(); for (int k = 0; k < 10; ++k) g.time = float(k) * .05f, g.level += .002f, draw(g, bg, c, 1); b = t(); printf("moving water, one thread: %.0f ms\n", ms(b - a) / 10); g.stream = 0, draw(g, bg, c, 1); a = t(); for (int k = 0; k < 10; ++k) g.level += .001f, draw(g, bg, c, 1); b = t(); printf("level only, one thread: %.0f ms\n", ms(b - a) / 10); }
