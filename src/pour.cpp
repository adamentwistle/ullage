#include "pour.hpp"
#include <algorithm>
#include <cmath>

namespace ullage {
namespace { constexpr double kTau = 6.283185307179586, kSound = 343; double ease(double x) { x = std::clamp(x, 0., 1.); return x * x * (3 - 2 * x); } }

Vessel vessel(int place) { static constexpr Vessel shelf[] = {{.150, .034}, {.112, .036}, {.190, .030}, {.088, .032}, {.130, .040}, {.070, .028}}; return shelf[size_t(std::max(place, 0)) % std::size(shelf)]; }
double columnPitch(const Vessel &v, double level) { return kSound / (4 * (v.depth * (1 - std::clamp(level, 0., 1.)) + .62 * v.radius)); }

void Pourer::Reson::tune(double f, double q, double rate) { const double r = std::exp(-kTau / 2 * f / q / rate), w = kTau * f / rate; a1 = 2 * r * std::cos(w), a2 = -r * r, g = (1 - r) * std::sqrt(1 - 2 * r * std::cos(2 * w) + r * r); }
double Pourer::Reson::run(double x) { const double y = g * x + a1 * y1 + a2 * y2; y2 = y1, y1 = y; return y; }

Pourer::Pourer(double rate, uint32_t seed) : rate_(rate), rng_(seed) { bubbles_.reserve(512); }

void Pourer::begin(const Phrase &p) { p_ = p, on_ = true, at_ = 0, fade_ = fadeTo_ = 1, level_ = p.from, nextDrip_ = 0, rung_ = false, n_ = 0; bubbles_.clear(); ring_.fill(0); for (auto &c : col_) c.y1 = c.y2 = 0; for (auto &c : body_) c.y1 = c.y2 = 0; low_ = high_ = wander_ = 0; }
void Pourer::hush() { fadeTo_ = 0; }

void Pourer::bubble(double radius, double amp, double rise) {
    if (bubbles_.size() >= 500) return; const double f = std::clamp(3.26 / radius, 350., 9500.);  // Minnaert
    bubbles_.push_back({0, kTau * f / rate_, amp, std::exp(-(.13 / radius + .0072 * std::pow(radius, -1.5)) * .35 / rate_), 1 + rise / rate_});
}

void Pourer::render(float *out, size_t frames, float gain) {
    if (!on_) return;
    std::normal_distribution<double> g; std::uniform_real_distribution<double> u;
    const double len = p_.seconds, tail = p_.cue == Cue::Brim || p_.cue == Cue::Ring ? 2.6 : .7; const float left = float(std::cos((p_.pan + 1) * kTau / 8) * 1.414), right = float(std::sin((p_.pan + 1) * kTau / 8) * 1.414);
    for (size_t i = 0; i < frames; ++i, ++n_) {
        const double t = at_ += 1 / rate_; if (t > len + tail) { on_ = false; return; }
        fade_ += (fadeTo_ - fade_) * (12 / rate_); if (fadeTo_ == 0 && fade_ < .003) { on_ = false; return; }
        // How hard the water is coming: it opens gently and closes a little faster.
        const bool wet = p_.cue == Cue::Pour || p_.cue == Cue::Brim || p_.cue == Cue::Tap || p_.cue == Cue::Drain;
        double flow = wet ? ease(t / .35) * ease((len - t) / .3) : 0; if (p_.cue == Cue::Drain) flow *= .55;
        wander_ += (g(rng_) - wander_) * (14 / rate_); flow *= std::clamp(1 + 14 * wander_, .55, 1.45);
        if (n_ % 32 == 0) {
            level_ = p_.from + (p_.to - p_.from) * (p_.cue == Cue::Drain ? std::pow(std::clamp(t / len, 0., 1.), .8) : ease(t / len)); const double f = columnPitch(p_.glass, level_);
            for (size_t k = 0; k < 4; ++k) col_[k].tune(std::min(f * double(2 * k + 1), rate_ * .42), 17 + 5 * double(k), rate_);
            // A basin rings low and broad, and the same however long the water runs.
            body_[0].tune(310, 1.4, rate_), body_[1].tune(840, 1.1, rate_), body_[2].tune(2100, 1, rate_);
        }
        low_ += (g(rng_) - low_) * .30; high_ += (low_ - high_) * .02; const double hiss = (low_ - high_) * flow;
        if (wet && u(rng_) < (p_.cue == Cue::Drain ? 90 : 240) * flow / rate_) { const double r = (p_.cue == Cue::Drain ? .0019 : .00065) * std::exp(.5 * g(rng_)); bubble(r, .05 * std::pow(r / .00065, 1.2) * u(rng_), u(rng_) < .3 ? 7 : 0); }
        if (p_.cue == Cue::Drips) { static constexpr double when[] = {.05, 1.0, 2.2}; if (nextDrip_ < 3 && t > when[nextDrip_]) { bubble(.0024 - .0002 * nextDrip_, .75, 9), bubble(.0011, .22, 5); ++nextDrip_; } }
        double b = 0; for (Bubble &q : bubbles_) { b += q.amp * std::sin(q.phase); q.phase += q.step; q.step *= q.rise; q.amp *= q.decay; }
        if (n_ % 64 == 0) std::erase_if(bubbles_, [](const Bubble &q) { return q.amp < 1e-5; });
        double y;
        if (p_.cue == Cue::Tap) { double s = 0; for (auto &r : body_) s += r.run(hiss + .4 * b); y = .22 * s + .02 * hiss + .09 * b; }
        else { double s = 0; const double in = hiss * .5 + 3 * b; for (size_t k = 0; k < 4; ++k) s += col_[k].run(in) / double(1 + k); y = 1.5 * s + .07 * hiss + .45 * b; }
        // Filled to the brim: the glass itself is touched once, softly.
        if ((p_.cue == Cue::Brim && t > len + .12) || p_.cue == Cue::Ring) {
            if (!rung_) rung_ = true, ring_ = {.20, .11, .05, .025};
            static constexpr double part[] = {1, 2.32, 4.25, 6.63}, die[] = {1.1, 1.9, 3.4, 5}; const double f = 1150 * std::sqrt(.034 / p_.glass.radius); const double since = p_.cue == Cue::Ring ? t : t - len - .12;
            for (size_t k = 0; k < 4; ++k) { y += ring_[k] * .8 * std::sin(kTau * f * part[k] * since) * ease(since / .004); ring_[k] *= std::exp(-die[k] * 1.7 / rate_); }
        }
        y = std::tanh(y * 1.1) * fade_ * gain * ease((len + tail - t) / .5); out[2 * i] += float(y) * left, out[2 * i + 1] += float(y) * right;
    }
}
}
