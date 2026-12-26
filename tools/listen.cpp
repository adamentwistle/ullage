// Writes the sounds of the app to WAV files, through the same code that plays them.
#include <cstdio>
#include <string>
#include <cmath>
#include "../src/score.hpp"
using namespace std; using namespace ullage;
void save(const string &path, const vector<float> &v) { FILE *f = fopen(path.c_str(), "wb"); if (!f) return; auto w4 = [&](uint32_t x) { fwrite(&x, 4, 1, f); }; auto w2 = [&](uint16_t x) { fwrite(&x, 2, 1, f); }; fwrite("RIFF", 1, 4, f), w4(uint32_t(36 + v.size() * 2)), fwrite("WAVEfmt ", 1, 8, f), w4(16), w2(1), w2(2), w4(48000), w4(192000), w2(4), w2(16), fwrite("data", 1, 4, f), w4(uint32_t(v.size() * 2)); float pk = 0; double sq = 0; for (float x : v) pk = max(pk, fabsf(x)), sq += x * x, w2(uint16_t(int16_t(lrintf(fminf(fmaxf(x, -1), 1) * 32767)))); fclose(f); printf("%-44s %5.1f s  peak %.2f  loudness %.1f dB\n", path.c_str(), double(v.size()) / 96000, double(pk), 10 * log10(sq / double(v.size()) + 1e-12)); }
struct Tape { vector<float> v; Pourer p; void play(const Phrase &f) { p.begin(f); while (p.busy()) wait(.01); } void wait(double s) { const size_t n = size_t(s * 48000); v.resize(v.size() + 2 * n); p.render(v.data() + v.size() - 2 * n, n, .8f); } };
int main(int argc, char **argv) {
    const string d = argc > 1 ? argv[1] : "listen"; auto one = [&](const char *name, auto &&f) { Tape t; t.wait(.2); f(t); t.wait(.3); save(d + "/" + name, t.v); };
    one("1-whole-glass.wav", [](Tape &t) { t.play({Cue::Pour, vessel(0), .02, .97, 14, 0}); t.play({Cue::Brim, vessel(0), .97, 1, .6, 0}); });
    one("2-same-glass-low-half-nearly-full.wav", [](Tape &t) { for (double l : {.15, .5, .85}) t.play({Cue::Pour, vessel(0), l - .06, l, 3, 0}), t.wait(1.2); });
    one("3-size-unknown.wav", [](Tape &t) { t.play({Cue::Tap, vessel(0), 0, 0, 4, 0}); });
    one("4-stalled.wav", [](Tape &t) { t.play({Cue::Drips, vessel(0), 0, 0, 3, 0}); });
    one("5-finished-then-stopped-early.wav", [](Tape &t) { t.play({Cue::Brim, vessel(0), .85, 1, 2.2, 0}); t.wait(1.5); t.play({Cue::Drain, vessel(0), .6, 0, 2.2, 0}); });
    // Three jobs for ninety seconds, as the app would really play them.
    one("6-three-jobs-for-ninety-seconds.wav", [](Tape &t) { Score s; for (double at = 0; at < 90; at += .1) { vector<Job> js; auto job = [&](int id, double start, double len) { if (at < start + 8) return; Job j; j.id = id; const double l = (at - start) / len; if (l >= 1) j.state = State::Full, j.level = 1; else j.state = State::Filling, j.level = l, j.left = len - (at - start); js.push_back(j); }; job(1, -8, 60); job(2, 0, 82); if (at > 20) { Job u; u.id = 3; u.state = at > 70 ? State::Over : State::Running; js.push_back(u); } if (auto h = s.next(at, js, t.p.busy())) t.p.begin(h->phrase); t.wait(.1); } });
}
