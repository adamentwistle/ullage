// A glass of water, ray traced in front of whatever picture stands behind it.
#pragma once
#include <cstdint>
#include <vector>

namespace ullage {

struct Picture { int w = 0, h = 0; std::vector<uint32_t> px; };  // 0xAARRGGBB, premultiplied, as cairo keeps it

struct Glass {
    float x = 0, table = 0;    // where it stands: middle of its foot, in pixels
    float height = 300;        // in pixels, foot to rim
    float level = 0;           // 0 to 1, how much of the inside is water
    float stream = 0;          // 0 to 1, how much water is falling in
    float time = 0;            // seconds, moves the ripples
    float slim = .245f;        // radius over height
    bool dark = false;
    bool bare = false;         // no glass at all: only water, running away
};

struct Box { int x = 0, y = 0, w = 0, h = 0; };
Box bounds(const Glass &g, int w, int h);

// One glass as last drawn. A ray that misses the surface looks the same for every level between `above` and `below`:
// the highest point where it touched water and the lowest where it touched air inside the glass. Keeping it means that only what the water has touched is traced again.
struct Canvas { Box box; std::vector<uint32_t> px; std::vector<uint8_t> wet; std::vector<float> above, below; std::vector<unsigned> path; Glass last; const Picture *on = nullptr; };
// Draws the glass in front of `behind`. Only the part inside bounds() is kept, in canvas.px.
void draw(const Glass &g, const Picture &behind, Canvas &canvas, int threads = 2);

}
