// Runs a list of commands in a private terminal, follows them from outside, and scores what was claimed.
// trial FOLDER SCRIPT: every line of SCRIPT is  label|expected end (full, short, over, none)|command
// Lines starting with "+" run together with the line before. Watches only what it starts itself.
#include <pty.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <thread>
#include "../src/watch.hpp"
using namespace std; using namespace ullage;
struct Run { string label, want, cmd; int pid = 0, tty = -1; double start = 0, end = 0; vector<pair<double, double>> heard; int unknown = 0; string last = "none"; double firstShown = -1; bool still = false; };
double now() { return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int argc, char **argv) {
    if (argc < 3) return 1;
    vector<vector<Run>> sets; ifstream f(argv[2]); if (!f || chdir(argv[1])) return 1; for (string l; getline(f, l);) { if (l.empty() || l[0] == '#') continue; const bool with = l[0] == '+'; if (with) l.erase(0, 1); istringstream s(l); Run r; getline(s, r.label, '|'), getline(s, r.want, '|'), getline(s, r.cmd); if (!with) sets.emplace_back(); sets.back().push_back(r); }
    for (auto &set : sets) {
        Watching how; how.root = getpid(); Watcher w(how); map<int, Run *> by;
        for (Run &r : set) { r.start = now(); r.pid = forkpty(&r.tty, nullptr, nullptr, nullptr); if (!r.pid) { execlp("bash", "bash", "--norc", "--noprofile", "-c", ("set -m; " + r.cmd).c_str(), nullptr); _exit(1); } by[r.pid] = &r; }
        size_t live = set.size(); int extra = 0;
        while (live || extra++ < 3) {
            const double t = now(); for (const Job &j : w.look(t)) { Run *r = nullptr; for (auto &x : by) { if (j.state >= State::Full ? x.second->last != "none" && x.second->tty == -100 - j.id : false) r = x.second; }
                // the job's shell is its parent
                if (!r) { ifstream st("/proc/" + to_string(j.id) + "/stat"); string s; getline(st, s); if (size_t c = s.rfind(')'); c != string::npos) { istringstream i(s.substr(c + 1)); char q; int pp = 0; i >> q >> pp; if (by.count(pp)) r = by[pp]; } static map<int, Run *> seen; if (r) seen[j.id] = r; else if (seen.count(j.id)) r = seen[j.id]; }
                if (!r) continue; if (r->firstShown < 0) r->firstShown = t - r->start;
                if (j.state == State::Full) r->last = "full"; else if (j.state == State::Short) r->last = "short"; else if (j.state == State::Over) r->last = "over"; else { r->last = "alive"; r->still |= j.state == State::Still; if (j.level) r->heard.push_back({t, *j.level}); else ++r->unknown; } }
            for (Run &r : set) if (r.tty >= 0) { char b[4096]; fd_set fs; FD_ZERO(&fs); FD_SET(r.tty, &fs); timeval tv{0, 0}; if (select(r.tty + 1, &fs, nullptr, nullptr, &tv) > 0 && read(r.tty, b, sizeof b) <= 0) {} int st; if (!r.end && waitpid(r.pid, &st, WNOHANG) == r.pid) r.end = now(), --live, close(r.tty), r.tty = -1; }
            this_thread::sleep_for(chrono::milliseconds(250));
        }
        for (Run &r : set) { const double d = r.end - r.start; double sum = 0, worst = 0; for (auto &[t, v] : r.heard) { const double e = fabs(v - (t - r.start) / d); sum += e, worst = max(worst, e); }
            const bool judged = r.want == "full" && !r.heard.empty();
            printf("%s|%.1f|%.1f|%zu|%d|%s|%s|%s|%.1f|%.1f\n", r.label.c_str(), d, r.firstShown, r.heard.size(), r.unknown, r.want.c_str(), r.last.c_str(), r.still ? "still" : "", judged ? 100 * sum / double(r.heard.size()) : -1, judged ? 100 * worst : -1); fflush(stdout); }
    }
}
