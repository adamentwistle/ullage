#include <gtest/gtest.h>
#include <cmath>
#include <random>
#include "pour.hpp"
#include "score.hpp"
#include "app/say.hpp"
#include "glass.hpp"
using namespace ullage;
namespace {
std::vector<float> play(const Phrase &p, double secs) { Pourer q; q.begin(p); std::vector<float> v(size_t(secs * 48000) * 2); q.render(v.data(), v.size() / 2, 1); return v; }
double power(const std::vector<float> &v, double at, double f) { double sum = 0; const size_t n = 2400, s = size_t(at * 48000); for (int part = 0; part < 14; ++part) { double re = 0, im = 0; for (size_t i = 0; i < n; ++i) { const double x = double(v[2 * (s + size_t(part) * n + i)]) * (.5 - .5 * std::cos(6.28318 * double(i) / double(n))), w = 6.283185307 * f * double(i) / 48000; re += x * std::cos(w), im += x * std::sin(w); } sum += re * re + im * im; } return sum; }
double strongest(const std::vector<float> &v, double at) { double best = 0, bf = 0; for (double f = 350; f < 3200; f *= 1.015) if (const double p = power(v, at, f); p > best) best = p, bf = f; return bf; }
double loud(const std::vector<float> &v, double a, double b) { double s = 0; const size_t i0 = size_t(a * 48000) * 2, i1 = size_t(b * 48000) * 2; for (size_t i = i0; i < i1; ++i) s += double(v[i]) * double(v[i]); return std::sqrt(s / double(i1 - i0)); }
Job job(int id, double level, double left) { Job j; j.id = id, j.name = "gzip", j.words = {"gzip"}, j.level = level, j.left = left, j.state = State::Filling; return j; }
}
TEST(Pour, PitchTellsTheLevel) { for (int place : {0, 1, 2}) for (double l : {.2, .5, .75}) { const auto v = play({Cue::Pour, vessel(place), l, l, 2, 0}, 2.8); EXPECT_NEAR(strongest(v, .6) / columnPitch(vessel(place), l), 1, .06) << place << " " << l; } }
TEST(Pour, UnknownSizeHasNoRisingPitch) { const auto v = play({Cue::Tap, vessel(0), 0, 0, 4, 0}, 5); const double lowEarly = power(v, .5, 310) / power(v, .5, 1500), lowLate = power(v, 2.8, 310) / power(v, 2.8, 1500); EXPECT_NEAR(std::log2(lowEarly / lowLate), 0, 1.6); }
TEST(Pour, EveryCueStartsAndEndsQuietlyAndNeverClips) { for (Cue c : {Cue::Pour, Cue::Brim, Cue::Tap, Cue::Drips, Cue::Drain, Cue::Ring}) { const auto v = play({c, vessel(0), .3, .6, 2, .4}, 6); float peak = 0, step = 0; for (size_t i = 2; i < v.size(); ++i) peak = std::max(peak, std::fabs(v[i])), step = std::max(step, std::fabs(v[i] - v[i - 2])); EXPECT_LT(peak, 1.35f); EXPECT_GT(peak, .02f); EXPECT_LT(step, .6f); EXPECT_LT(std::fabs(v[0]), .01f); EXPECT_LT(loud(v, 5.5, 6), 1e-6); } }
TEST(Pour, HushEndsWithinHalfASecond) { Pourer q; q.begin({Cue::Pour, vessel(0), 0, 1, 10, 0}); std::vector<float> v(48000 * 2); q.render(v.data(), 48000, 1); q.hush(); std::fill(v.begin(), v.end(), 0.f); q.render(v.data(), 48000, 1); EXPECT_FALSE(q.busy()); EXPECT_LT(loud(v, .6, 1), 1e-6); }

TEST(Score, AnHourIsMostlySilence) {
    Score s; double sounding = 0, until = 0; int pours = 0; for (double t = 0; t < 3600; t += .1) { if (auto h = s.next(t, {job(1, t / 3600, 3600 - t)}, t < until)) sounding += h->phrase.seconds, until = t + h->phrase.seconds + .7, ++pours; }
    EXPECT_LT(sounding, 90); EXPECT_GE(pours, 9); EXPECT_LE(pours, 16);
}
TEST(Score, GlassesTakeTurnsAndAreAllHeard) { Score s; double until = 0; std::map<int, int> n; for (double t = 0; t < 120; t += .1) { std::vector<Job> js; for (int i = 1; i < 5; ++i) js.push_back(job(i, t / 200, 200 - t)); const bool busy = t < until; const auto h = s.next(t, js, busy); if (h) { EXPECT_FALSE(busy); ++n[h->id]; until = t + h->phrase.seconds + .7; } } EXPECT_EQ(n.size(), 4u); for (auto &x : n) EXPECT_GE(x.second, 2); }
TEST(Score, EndingsAreHeardOnceAndDifferently) { for (auto [state, cue] : {std::pair{State::Full, Cue::Brim}, {State::Short, Cue::Drain}, {State::Over, Cue::Tap}}) { Score s; Job j = job(1, .5, 50); s.next(0, {j}, false); j.state = state; auto h = s.next(1, {j}, false); ASSERT_TRUE(h); EXPECT_EQ(h->phrase.cue, cue); for (double t = 5; t < 900; t += 1) EXPECT_FALSE(s.next(t, {j}, false)); } }
TEST(Score, SilentAndHushedMeanNothingIsPlayed) { Score s; s.manner = Manner::Silent; for (double t = 0; t < 100; ++t) EXPECT_FALSE(s.next(t, {job(1, t / 100, 100 - t)}, false)); Score q; q.hush(1, true); for (double t = 0; t < 100; ++t) EXPECT_FALSE(q.next(t, {job(1, t / 100, 100 - t)}, false)); Job j = job(1, 1, 0); j.state = State::Full; EXPECT_FALSE(q.next(200, {j}, false)); }
TEST(Score, NearTheEndWaitsForTheEnd) { Score s; s.manner = Manner::NearTheEnd; double first = -1; for (double t = 0; t < 100 && first < 0; t += .2) if (s.next(t, {job(1, t / 100, 100 - t)}, false)) first = t; EXPECT_GT(first, 80); }
TEST(Score, EachGlassKeepsItsPlace) { Score s; EXPECT_EQ(s.place(7), 0); EXPECT_EQ(s.place(9), 1); s.forget(7); EXPECT_EQ(s.place(9), 1); EXPECT_EQ(s.place(11), 0); }
TEST(Score, AStallIsMentionedOnceInAWhile) { Score s; Job j = job(1, .4, 0); s.next(0, {j}, false); j.state = State::Still; j.left.reset(); int n = 0; for (double t = 20; t < 520; t += .5) if (auto h = s.next(t, {j}, false)) { ++n; EXPECT_EQ(h->phrase.cue, Cue::Drips); } EXPECT_EQ(n, 1); }

TEST(Score, AQuietJobOfUnknownSizeStaysQuiet) { Score s; Job j = job(1, 0, 0); j.level.reset(), j.left.reset(), j.state = State::Running; EXPECT_TRUE(s.next(0, {j}, false)); j.state = State::Still; for (double t = 10; t < 3600; ++t) EXPECT_FALSE(s.next(t, {j}, false)); }

TEST(Say, TimeLeftReadsLikeAPerson) { EXPECT_EQ(status(job(1, .5, 8)), "Nearly there"); EXPECT_EQ(status(job(1, .5, 30)), "Under a minute left"); EXPECT_EQ(status(job(1, .5, 65)), "About 1 minute left"); EXPECT_EQ(status(job(1, .5, 250)), "About 4 minutes left"); EXPECT_EQ(status(job(1, .5, 4800)), "About 1 hour 20 minutes left"); EXPECT_EQ(status(job(1, .5, 7170)), "About 2 hours left"); }
TEST(Say, TitlesAreWhatYouWouldCallIt) { Job j; j.name = "cargo", j.words = {"cargo", "build", "--release"}; EXPECT_EQ(title(j), "cargo build"); j.name = "python3", j.words = {"python3", "/home/x/train.py", "--fast"}; EXPECT_EQ(title(j), "train.py"); j.words = {"python3", "-c", "import os"}; EXPECT_EQ(title(j), "python3"); j.about = "film.mkv", j.folder = "/x/Videos"; EXPECT_EQ(title(j), "film.mkv"); EXPECT_EQ(source(j), "python3, in Videos"); j.about.clear(); EXPECT_EQ(source(j), "In Videos"); j.folder = "/"; EXPECT_EQ(source(j), ""); }
TEST(Say, OddNamesAreMadeSafe) { Job j; j.name = "cat", j.words = {"cat"}; j.about = "odd\nname"; EXPECT_EQ(title(j), "odd name"); j.about = "bad\xff\xc3.bin"; EXPECT_EQ(title(j), "bad??.bin"); j.about = "日本語 é"; EXPECT_EQ(title(j), "日本語 é"); }
TEST(Say, LongNamesKeepBothEndsAndWholeLetters) { EXPECT_EQ(shorten("short.txt", 20), "short.txt"); EXPECT_EQ(shorten("abcdefghijklmnopqrstuvwxyz", 11), "abcdef\u2026wxyz"); EXPECT_EQ(shorten("ééééééééééééé", 6), "ééé\u2026éé"); }

Picture bar() { Picture bg; bg.w = 300, bg.h = 400; bg.px.assign(300 * 400, 0xffF4C430); for (int y = 0; y < 400; ++y) for (int x = 150; x < 170; ++x) bg.px[size_t(y * 300 + x)] = 0xff14306B; return bg; }
Glass tumbler() { Glass g; g.x = 150, g.table = 360, g.height = 300; return g; }
TEST(Glass, WaterBendsWhatIsBehindIt) {
    const Picture bg = bar(); Glass g = tumbler(); Canvas empty, full; draw(g, bg, empty); g.level = .9f; draw(g, bg, full);
    auto dark = [&](const Canvas &c) { int n = 0; for (int x = 0; x < c.box.w; ++x) n += (c.px[size_t((220 - c.box.y) * c.box.w + x)] >> 16 & 255) < 90; return n; }; EXPECT_GT(dark(full), dark(empty) + 10);   // the bar looks wider through water
    EXPECT_EQ(full.px[0], bg.px[0]);
}
TEST(Glass, DrawingOnlyWhatMovedGivesTheSamePicture) {
    const Picture bg = bar(); Glass g = tumbler(); Canvas kept; g.level = .2f; draw(g, bg, kept);
    for (int k = 1; k <= 30; ++k) { g.level = .2f + .02f * float(k), g.stream = k < 30 ? .75f : 0, g.time = k < 30 ? float(k) * .06f : 0; draw(g, bg, kept); if (k == 15 || k == 30) { Canvas once; draw(g, bg, once); size_t off = 0; for (size_t i = 0; i < once.px.size(); ++i) { int d = 0; for (int c : {0, 8, 16}) d = std::max(d, std::abs(int(once.px[i] >> c & 255) - int(kept.px[i] >> c & 255))); off += d > 24; } EXPECT_LT(double(off) / double(once.px.size()), k == 30 ? 1e-9 : .004) << k; } }
}
TEST(Glass, NoTraceOfTheOldLevelIsLeft) {
    std::mt19937 r(3); std::uniform_real_distribution<float> u; Picture bg; bg.w = 1000, bg.h = 680; bg.px.assign(1000 * 680, 0xffF4C430);
    for (int y = 0; y < 680; ++y) for (int x = 0; x < 1000; ++x) { if ((x / 70 + y / 170) % 3 == 0) bg.px[size_t(y * 1000 + x)] = 0xff14306B; if (y > 500) bg.px[size_t(y * 1000 + x)] = 0xffE3B01F; }
    for (int run = 0; run < 14; ++run) { Glass g; g.x = 730, g.table = 566, g.height = 460; Canvas kept; g.level = .3f + .5f * u(r); draw(g, bg, kept);
        for (int k = 0; k < 12; ++k) { const bool pours = u(r) < .7f; g.level = std::min(1.f, g.level + (u(r) < .2f ? .15f : .012f) * u(r)), g.stream = pours ? .3f + .5f * u(r) : 0, g.time = pours ? u(r) * 900 : 0; draw(g, bg, kept, 4); }
        g.stream = 0, g.time = 0, g.level = std::min(1.f, g.level + .1f * u(r)); draw(g, bg, kept, 4); Canvas once; draw(g, bg, once, 4); size_t off = 0; for (size_t i = 0; i < once.px.size(); ++i) off += once.px[i] != kept.px[i]; EXPECT_EQ(off, 0u) << run; }
}
TEST(Glass, SurvivesOddSizes) { Picture bg; bg.w = 40, bg.h = 30; bg.px.assign(1200, 0xff808080); Canvas c; for (float h : {1.f, 20.f, 900.f}) for (float x : {-50.f, 0.f, 39.f}) for (float l : {0.f, .5f, 1.f}) { Glass g; g.x = x, g.table = 25, g.height = h, g.level = l, g.stream = 1; draw(g, bg, c); g.bare = true; draw(g, bg, c); } SUCCEED(); }
