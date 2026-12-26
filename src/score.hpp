// Decides what is heard and when. Mostly nothing: a few seconds of water each time a glass has gained enough,
// one glass at a time, and the last stretch poured out in full.
#pragma once
#include <map>
#include <optional>
#include <vector>
#include "pour.hpp"
#include "watch.hpp"

namespace ullage {

enum class Manner { NowAndThen, NearTheEnd, Silent };
struct Heard { int id = 0; Phrase phrase; };

class Score {
public:
    Manner manner = Manner::NowAndThen;
    // Called several times a second with every glass on the shelf. `playing` is the glass being heard now, or 0.
    std::optional<Heard> next(double now, const std::vector<Job> &jobs, bool busy);
    std::optional<Heard> ask(double now, const Job &job);   // "let me hear it now"
    void hush(int id, bool quiet); bool hushed(int id) const;
    int place(int id);                                      // which glass on the shelf, kept for its lifetime
    void forget(int id);
private:
    struct Part { int place = 0; double heard = -1, last = -1e9, stalled = 0; bool met = false, ended = false, quiet = false, closing = false; };
    std::map<int, Part> parts_; double free_ = -1e9; int turn_ = 0; double pan(int place) const;
    Phrase pour(Part &p, double to, double seconds);
};

}
