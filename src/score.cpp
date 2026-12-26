#include "score.hpp"
#include <algorithm>
#include <cmath>
#include <set>

namespace ullage {
namespace { constexpr double kStep = .10, kGap = 5, kClosing = 14; }

int Score::place(int id) { auto i = parts_.find(id); if (i != parts_.end()) return i->second.place; std::set<int> used; for (auto &p : parts_) used.insert(p.second.place); int k = 0; while (used.count(k)) ++k; parts_[id].place = k; return k; }
void Score::forget(int id) { parts_.erase(id); }
void Score::hush(int id, bool quiet) { place(id); parts_[id].quiet = quiet; }
bool Score::hushed(int id) const { const auto i = parts_.find(id); return i != parts_.end() && i->second.quiet; }
double Score::pan(int place) const { static constexpr double at[] = {0, .45, -.45, .7, -.7, .2}; return at[size_t(place) % 6]; }

Phrase Score::pour(Part &p, double to, double seconds) { Phrase f; f.glass = vessel(p.place), f.pan = pan(p.place), f.from = std::clamp(p.heard < 0 ? to - .06 : std::min(p.heard, to), 0., 1.), f.to = to, f.seconds = seconds; p.heard = to; return f; }

std::optional<Heard> Score::ask(double now, const Job &j) {
    place(j.id); Part &p = parts_[j.id]; Heard h{j.id, {}}; p.last = now; free_ = now + 3 + kGap;
    if (j.state == State::Full) h.phrase = {Cue::Brim, vessel(p.place), .9, 1, 1.4, pan(p.place)};
    else if (j.state == State::Still && j.level) h.phrase = {Cue::Drips, vessel(p.place), 0, 0, 3, pan(p.place)};
    else if (j.level) { p.heard = std::max(0., *j.level - .06); h.phrase = pour(p, *j.level, 3); }
    else h.phrase = {Cue::Tap, vessel(p.place), 0, 0, 3, pan(p.place)};
    return h;
}

std::optional<Heard> Score::next(double now, const std::vector<Job> &jobs, bool busy) {
    for (const Job &j : jobs) place(j.id);
    if (manner == Manner::Silent) { for (const Job &j : jobs) { Part &p = parts_[j.id]; p.met = true; if (j.state >= State::Full) p.ended = true; if (j.level) p.heard = *j.level; } return {}; }
    if (busy) return {};
    // Endings first: they are what the listener is waiting for.
    for (const Job &j : jobs) { Part &p = parts_[j.id]; if (j.state < State::Full || p.ended) continue; if (p.quiet) { p.ended = true; continue; } p.ended = true, p.last = now, free_ = now + 4;
        Phrase f{Cue::Brim, vessel(p.place), std::clamp(p.heard, .72, .97), 1, 2.2, pan(p.place)};
        if (j.state == State::Short) f.cue = Cue::Drain, f.from = std::max(.15, j.level.value_or(.5)), f.to = 0; else if (j.state == State::Over) f.cue = Cue::Tap, f.seconds = 1.2;
        return Heard{j.id, f}; }
    // A glass about to be full is poured out in one go.
    for (const Job &j : jobs) { Part &p = parts_[j.id]; if (p.quiet || p.closing || j.state != State::Filling || !j.left || *j.left > kClosing || *j.level < .8 || now - p.last < 1.5) continue; p.closing = true, p.met = true, p.last = now, free_ = now + *j.left + 1; const double secs = std::clamp(*j.left - 1, 1.5, kClosing); return Heard{j.id, pour(p, .97, secs)}; }
    if (now < free_ || manner == Manner::NearTheEnd) return {};
    // Otherwise the glasses take turns.
    const size_t n = jobs.size(); for (size_t k = 0; k < n; ++k) {
        const Job &j = jobs[(size_t(turn_) + k) % n]; Part &p = parts_[j.id]; if (p.quiet || j.state >= State::Full) continue; std::optional<Heard> h;
        if (j.state == State::Still) { if (!j.level) continue; if (now - p.stalled > 600 || !p.stalled) p.stalled = now, h = Heard{j.id, {Cue::Drips, vessel(p.place), 0, 0, 3, pan(p.place)}}; }
        else if (j.level) { p.stalled = 0; const double gained = *j.level - std::max(p.heard, 0.); if (!p.met || (gained >= kStep && now - p.last > 12) || now - p.last > 600) h = Heard{j.id, pour(p, *j.level, std::clamp(1.6 + 12 * gained, 2.2, 4.))}; }
        else { p.stalled = 0; if (!p.met || now - p.last > (p.last < 0 ? 0 : 180)) h = Heard{j.id, {Cue::Tap, vessel(p.place), 0, 0, 2.6, pan(p.place)}}; }
        if (h) { p.met = true, p.last = now, free_ = now + h->phrase.seconds + kGap, turn_ = int((size_t(turn_) + k + 1) % n); return h; }
    }
    return {};
}
}
