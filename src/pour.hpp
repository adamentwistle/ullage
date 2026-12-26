// The sound of water, made from its physics: a falling stream, the bubbles it drags under, and the column of
// air left above the water, whose pitch rises as the glass fills.
#pragma once
#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace ullage {

struct Vessel { double depth = .145, radius = .034; };   // metres, inside
Vessel vessel(int place);                                // a different glass for each place on the shelf
double columnPitch(const Vessel &v, double level);       // hertz

enum class Cue { Pour, Brim, Tap, Drips, Drain, Ring };
// Pour:  from one level to another.            Brim: the last of it, to the top, then the glass rings.
// Tap:   water running away, with no glass under it, so no pitch and no promise.
// Drips: it has stalled.                       Drain: it ended before it was full.

struct Phrase { Cue cue = Cue::Pour; Vessel glass; double from = 0, to = 0, seconds = 3; double pan = 0; };

class Pourer {
public:
    explicit Pourer(double rate = 48000, uint32_t seed = 7);
    void begin(const Phrase &p);
    void hush();                      // fades out quickly
    bool busy() const { return on_; }
    // Adds nothing when idle. Interleaved stereo.
    void render(float *out, size_t frames, float gain);
private:
    struct Reson { double y1 = 0, y2 = 0, a1 = 0, a2 = 0, g = 0; void tune(double f, double q, double rate); double run(double x); };
    struct Bubble { double phase = 0, step = 0, amp = 0, decay = 0, rise = 0; };
    void bubble(double radius, double amp, double rise);
    double rate_; std::mt19937 rng_; Phrase p_; bool on_ = false; double at_ = 0, fade_ = 1, fadeTo_ = 1; std::array<Reson, 4> col_{}; std::array<Reson, 3> body_{}; std::array<double, 4> ring_{}; std::vector<Bubble> bubbles_; double low_ = 0, high_ = 0, wander_ = 0, level_ = 0; int nextDrip_ = 0; bool rung_ = false; uint64_t n_ = 0;
};

}
