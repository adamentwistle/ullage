// Follows long jobs from the outside, through /proc. It never opens a job's files: it reads how far
// along the system says each one is. When that cannot be trusted it says so rather than guess.
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ullage {

enum class State {
    Filling,   // the level is known and rising
    Running,   // working, but there is no honest way to say how far along it is
    Still,     // alive, with nothing moving for a while
    Full,      // finished
    Short,     // ended before it was full: stopped, cancelled or failed
    Over,      // ended, and the level was never known
};

struct Job {
    int id = 0;                   // the process group: one shell command, pipes included
    std::string name, folder;
    std::string about;            // the file or folder it is working through, when one can be named
    std::vector<std::string> words;
    State state = State::Running;
    std::optional<double> level;  // 0 to 1
    double age = 0;               // seconds since the command began
    std::optional<double> left;   // seconds, at the recent pace
    bool aside = false;           // it turned out to be a server, waiting for others: not a job after all
};

struct Watching {
    int root = 0;              // when set, only this process's descendants are ever looked at
    double patience = 8;       // seconds before a command counts as long
    double stillAfter = 10;
};

class Watcher {
public:
    explicit Watcher(Watching how = {});
    // Looks once. `now` is in seconds on any steady clock. Finished jobs are reported one last time.
    std::vector<Job> look(double now);

private:
    struct Input { double size = 0, first = 0, high = 0; int moves = 0; bool written = false; };
    struct Member {
        std::map<std::string, double> before;   // for programs that take their files one after another: bytes ahead of each file
        bool sized = false, whole = false, never = false; double total = 0, read0 = 0; std::map<std::string, Input> inputs; };
    struct Track {
        Job job; bool shown = false, doubt = false, active = false; double since = 0, moved = 0, checked = 0, cpu = 0, io = 0, lastLook = 0;
        std::map<int, Member> members; std::vector<std::pair<double, double>> pace;
    };
    Watching how_; std::map<std::pair<int, unsigned long long>, Track> tracks_; double tick_, boot_;
};

}
