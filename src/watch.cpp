#include "watch.hpp"
#include <numeric>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using std::string; using std::vector;
namespace ullage {
namespace {

struct Proc { int pid = 0, parent = 0, group = 0, session = 0, tty = 0, front = 0; double cpu = 0; unsigned long long born = 0; char state = '?'; };
struct Fd { string path; double at = 0, size = 0; bool writes = false; };

string slurp(const string &path) { std::ifstream f(path, std::ios::binary); std::ostringstream s; s << f.rdbuf(); return s.str(); }
string link(const string &path) { char b[4096]; const ssize_t n = readlink(path.c_str(), b, sizeof b); return n > 0 ? string(b, size_t(n)) : string(); }
string base(int pid) { return "/proc/" + std::to_string(pid); }

std::optional<Proc> stat(int pid) {
    const string s = slurp(base(pid) + "/stat"); const size_t close = s.rfind(')'); if (close == string::npos) return {};
    Proc p; p.pid = pid; std::istringstream i(s.substr(close + 1)); string skip; double user = 0, sys = 0, cuser = 0, csys = 0;
    i >> p.state >> p.parent >> p.group >> p.session >> p.tty >> p.front; for (int k = 0; k < 5; ++k) i >> skip;
    i >> user >> sys >> cuser >> csys; for (int k = 0; k < 4; ++k) i >> skip; i >> p.born; p.cpu = user + sys + cuser + csys;
    if (!i) return {}; return p;
}

void descend(int pid, vector<Proc> &out, int depth = 0) {
    if (depth > 40) return; std::istringstream i(slurp(base(pid) + "/task/" + std::to_string(pid) + "/children"));
    for (int child; i >> child;) if (auto p = stat(child)) { out.push_back(*p); descend(child, out, depth + 1); }
}

vector<Proc> everyone(int root) {
    vector<Proc> out; if (root) { descend(root, out); return out; }
    const uid_t me = getuid(); DIR *d = opendir("/proc"); if (!d) return out;
    while (const dirent *e = readdir(d)) { const int pid = atoi(e->d_name); struct ::stat st; if (pid <= 0 || ::stat(base(pid).c_str(), &st) || st.st_uid != me) continue; if (auto p = stat(pid)) out.push_back(*p); }
    closedir(d); return out;
}

vector<string> words(int pid) { vector<string> out; const string c = slurp(base(pid) + "/cmdline"); for (size_t i = 0; i < c.size();) { const size_t j = std::min(c.find('\0', i), c.size()); out.push_back(c.substr(i, j - i)); i = j + 1; } return out; }

vector<Fd> files(int pid) {
    vector<Fd> out; DIR *d = opendir((base(pid) + "/fd").c_str()); if (!d) return out;
    while (const dirent *e = readdir(d)) {
        if (!isdigit(static_cast<unsigned char>(e->d_name[0]))) continue; const string p = base(pid) + "/fd/" + e->d_name; Fd f; f.path = link(p);
        struct ::stat st; if (f.path.empty() || f.path[0] != '/' || ::stat(p.c_str(), &st) || !S_ISREG(st.st_mode)) continue;
        std::istringstream i(slurp(base(pid) + "/fdinfo/" + e->d_name)); string k; long flags = 0; i >> k >> f.at >> k >> std::oct >> flags; if (!i) continue;
        f.size = double(st.st_size), f.writes = (flags & O_ACCMODE) != O_RDONLY; out.push_back(f);
    }
    closedir(d); return out;
}

double bytesRead(int pid) { std::istringstream i(slurp(base(pid) + "/io")); string k; double v = 0; i >> k >> v; return v; }

// The size of what a command was asked to read. Sizes only: nothing is opened. Gives up on very large trees.
std::optional<double> weigh(const fs::path &p) {
    std::error_code e; const auto st = fs::symlink_status(p, e); if (e) return 0;
    if (fs::is_regular_file(st)) return double(fs::file_size(p, e)); if (!fs::is_directory(st)) return 0;
    double sum = 0; int budget = 60000;
    for (fs::recursive_directory_iterator i(p, fs::directory_options::skip_permission_denied, e), end; i != end; i.increment(e)) { if (e || --budget < 0) return {}; if (!i->is_symlink(e) && i->is_regular_file(e)) sum += double(i->file_size(e)); }
    return sum;
}

bool in(const string &s, std::initializer_list<const char *> l) { return std::any_of(l.begin(), l.end(), [&](const char *x) { return s == x; }); }
bool has(const vector<string> &w, std::initializer_list<const char *> l) { return std::any_of(w.begin() + (w.empty() ? 0 : 1), w.end(), [&](const string &x) { return in(x, l); }); }
bool starts(const vector<string> &w, std::initializer_list<const char *> l) { return std::any_of(w.begin(), w.end(), [&](const string &x) { return std::any_of(l.begin(), l.end(), [&](const char *y) { return x.rfind(y, 0) == 0; }); }); }

// Programs that read everything they are given, once, so bytes read against bytes named is a fair level.
bool readsAll(const string &n) { return in(n, {"cp", "mv", "tar", "bsdtar", "zip", "7z", "7za", "7zz", "gzip", "pigz", "xz", "zstd", "bzip2", "pbzip2", "lz4", "brotli", "cat", "md5sum", "sha1sum", "sha224sum", "sha256sum", "sha384sum", "sha512sum", "b2sum", "b3sum", "cksum", "sum"}); }

// Of those, the ones that finish one file before they open the next.
bool inOrder(const string &n) { return readsAll(n) && !in(n, {"cp", "mv", "tar", "bsdtar", "zip", "7z", "7za", "7zz", "pigz", "pbzip2"}); }

// Commands whose reading says nothing about how far along they are.
bool misleading(const string &n, const vector<string> &w) {
    if (in(n, {"sort", "rsync", "rclone", "less", "more", "man", "tail", "head", "watch", "git", "ssh", "scp", "sqlite3", "psql", "gdb", "qemu-system-x86_64"})) return true;
    if (n == "ffmpeg" && has(w, {"-ss", "-t", "-to", "-sseof", "-stream_loop", "-frames:v", "-vframes", "-filter_complex"})) return true;
    if (n == "dd" && starts(w, {"count=", "skip=", "seek="})) return true;
    if (in(n, {"cp", "mv"}) && (has(w, {"-n", "-u", "--no-clobber"}) || starts(w, {"--update"}))) return true;
    return in(n, {"tar", "bsdtar", "zip"}) && starts(w, {"--exclude", "-x", "--newer", "-N", "-T", "--files-from"}) && !(w.size() > 1 && w[1].find('f') != string::npos && w[1][0] == '-' && w[1].find("ex") == string::npos);
}
bool forLooking(const string &n) { return in(n, {"mpv", "vlc", "ffplay", "mplayer", "cmus", "ncmpcpp", "moc", "less", "more", "man", "vi", "vim", "nvim", "nano", "emacs", "helix", "hx", "micro", "top", "htop", "btop", "tmux", "screen", "zellij", "ssh", "mosh", "tail", "watch", "lazygit"}); }
bool shell(const string &n) { return in(n, {"sh", "bash", "zsh", "fish", "dash", "ksh", "nu", "-bash", "-zsh", "-fish", "-sh"}); }

// Commands that only start another one.
bool wrapper(const string &n) { return in(n, {"timeout", "nice", "ionice", "nohup", "env", "time", "stdbuf", "setsid", "chrt", "taskset", "systemd-inhibit"}); }

// Does it wait for others to connect? Then it has no end to wait for.
bool serves(const vector<Proc> &procs) {
    std::set<string> waiting; for (const char *kind : {"/net/tcp", "/net/tcp6"}) { std::istringstream all(slurp(base(procs.front().pid) + kind)); string line; std::getline(all, line); while (std::getline(all, line)) { std::istringstream l(line); string f; vector<string> w; while (w.size() < 10 && l >> f) w.push_back(f); if (w.size() == 10 && w[3] == "0A") waiting.insert("socket:[" + w[9] + "]"); } }
    if (waiting.empty()) return false;
    for (const Proc &p : procs) { std::error_code e; for (const auto &f : fs::directory_iterator(base(p.pid) + "/fd", e)) if (waiting.count(link(f.path().string()))) return true; }
    return false;
}

// A program that has taken over the whole terminal is being used, not waited for.
bool takesKeys(int pid) {
    const string t = link(base(pid) + "/fd/0"); if (t.rfind("/dev/pts/", 0) != 0 && t.rfind("/dev/tty", 0) != 0) return false;
    const int fd = open(t.c_str(), O_RDONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC); if (fd < 0) return false; termios m{}; const bool raw = !tcgetattr(fd, &m) && !(m.c_lflag & ICANON); close(fd); return raw;
}

}

Watcher::Watcher(Watching how) : how_(how), tick_(double(sysconf(_SC_CLK_TCK))), boot_(0) {}

vector<Job> Watcher::look(double now) {
    const vector<Proc> all = everyone(how_.root); std::map<int, vector<Proc>> groups; std::map<int, Proc> byPid; for (const Proc &p : all) byPid[p.pid] = p;
    for (const Proc &p : all) if (p.tty && p.group != p.session && p.state != 'Z') groups[p.group].push_back(p);
    timespec ts{}; clock_gettime(CLOCK_BOOTTIME, &ts); boot_ = double(ts.tv_sec) + double(ts.tv_nsec) / 1e9;
    std::set<std::pair<int, unsigned long long>> alive; vector<Job> out;
    for (auto &[id, procs] : groups) {
        // A process number can be used again, so a track is known by its birth as well. The group outlives its first
        // process in a pipe whose head finishes early.
        auto known = std::find_if(tracks_.begin(), tracks_.end(), [&](const auto &t) { return t.first.first == id; });
        const unsigned long long born = std::min_element(procs.begin(), procs.end(), [](const Proc &a, const Proc &b) { return a.born < b.born; })->born;
        if (known != tracks_.end() && known->first.second > born) known = tracks_.end();
        const auto key = known != tracks_.end() ? known->first : std::pair{id, born}; auto [it, fresh] = tracks_.try_emplace(key); Track &t = it->second; alive.insert(key);
        if (fresh) t.since = now, t.moved = now, t.checked = now;
        t.job.id = id; t.job.age = boot_ - double(key.second) / tick_;
        // Only the commands typed: what they start in turn (a compiler, a helper) is part of the same job.
        vector<const Proc *> heads; for (const Proc &p : procs) { const auto up = byPid.find(p.parent); if (up == byPid.end() || up->second.group != id) heads.push_back(&p); }
        if (heads.empty()) heads.push_back(&procs.front()); if (heads.size() > 8) heads.resize(8);
        for (const Proc *&h : heads) for (int hop = 0; hop < 4; ++hop) { const vector<string> w = words(h->pid); if (w.empty() || !wrapper(fs::path(w[0]).filename())) break; const auto kid = std::find_if(procs.begin(), procs.end(), [&](const Proc &p) { return p.parent == h->pid; }); if (kid == procs.end()) break; h = &*kid; }
        const Proc &lead = *heads.front();
        if (t.job.words.empty()) { t.job.words = words(lead.pid); if (t.job.words.empty()) continue; t.job.name = fs::path(t.job.words[0]).filename(); t.job.folder = link(base(lead.pid) + "/cwd"); }
        if (t.job.age < 1 || forLooking(t.job.name)) continue;
        // Is it doing anything?
        double cpu = 0, io = 0; for (const Proc &p : procs) cpu += p.cpu / tick_, io += bytesRead(p.pid);
        // Work done by helpers that have since ended goes missing from the sums, so a drop counts as movement.
        if (now - t.checked >= 2) { const double dt = now - t.checked; const bool busy = cpu < t.cpu || io < t.io || (cpu - t.cpu) / dt > .1 || (io - t.io) / dt > 2e5; if (busy && t.cpu + t.io > 0) t.moved = now, t.active = true; t.cpu = cpu, t.io = io, t.checked = now; }
        // The level, from the member of the pipe that can tell most plainly.
        std::optional<double> level; bool steady = false;
        for (const Proc *h : heads) {
            if (t.doubt) break;
            Member &m = t.members[h->pid]; const vector<string> w = words(h->pid); if (w.empty()) continue; const string name = fs::path(w[0]).filename(); const vector<Fd> open = files(h->pid);
            if (!m.sized) {
                m.sized = true, m.never = misleading(name, w) || shell(name); const bool all1 = readsAll(name); int big = 0; double largest = 0; bool gaveUp = false, first = true, unordered = false; vector<double> sizes; const fs::path cwd = link(base(h->pid) + "/cwd");
                for (size_t i = 1; i < w.size() && !m.never; ++i) {
                    if (w[i].empty() || w[i][0] == '-') continue; const fs::path p = w[i][0] == '/' ? fs::path(w[i]) : cwd / w[i];
                    const bool target = (i + 1 == w.size() && in(name, {"cp", "mv"})) || std::any_of(open.begin(), open.end(), [&](const Fd &f) { return f.writes && f.path == p; }) || (first && p.has_extension() && in(name, {"zip", "7z", "7za", "7zz"})); if (p.has_extension()) first = false;
                    if (target) continue; if (t.job.about.empty()) { std::error_code e; if (fs::exists(p, e)) t.job.about = p.filename().empty() ? p.parent_path().filename() : p.filename(); } if (!all1) { std::error_code e; if (fs::is_regular_file(p, e)) sizes.push_back(double(fs::file_size(p, e))); continue; }
                    const auto s = weigh(p); if (!s) { gaveUp = true; continue; }
                    if (inOrder(name)) { std::error_code e; const string real = fs::canonical(p, e); if (e || !fs::is_regular_file(p, e) || !m.before.emplace(real, m.total).second) unordered = true; }
                    m.total += *s;
                }
                for (double s : sizes) largest = std::max(largest, s); for (double s : sizes) big += s > .05 * largest && s > 1e6;
                if (unordered || gaveUp) m.before.clear();
                if (big > 1) m.never = true;                      // several inputs, and no telling in what order
                m.whole = all1 && !gaveUp && m.total > 4e6 && !(in(name, {"tar", "bsdtar", "zip", "7z", "7za", "7zz"}) && m.total < 4e6);
            }
            if (m.never) continue;
            const Fd *best = nullptr; for (const Fd &f : open) if (!f.writes && f.size > 4e6 && std::none_of(open.begin(), open.end(), [&](const Fd &o) { return o.writes && o.path == f.path; }) && (!best || f.size > best->size)) best = &f;
            std::optional<double> v; bool sure = false;
            if (best) {
                auto [i, isNew] = m.inputs.try_emplace(best->path); Input &x = i->second; if (isNew) x.first = now, x.size = best->size, x.high = best->at;
                if (best->at > x.high) ++x.moves;
                // Settling in: many programs look at the end of a file before they start on it.
                if (now - x.first < 1.5) x.high = best->at, x.moves = 0; else { if (best->at < x.high - .03 * best->size) t.doubt = true; x.high = std::max(x.high, best->at); }
                // Another large file under way at the same time: the biggest one alone does not tell.
                if (!m.whole) for (const Fd &f : open) if (!f.writes && f.at > 0 && f.size > .05 * best->size && f.path != best->path) t.doubt = true;
                if (best->size > x.size * 1.02) t.doubt = true;   // still being written by something else
                if (m.total < 1.05 * best->size || !m.whole) { int large = 0; for (const auto &q : m.inputs) large += q.second.size > .05 * best->size; if (large > 1 && !m.whole) t.doubt = true; v = std::clamp(best->at / best->size, 0., 1.); sure = x.moves >= (readsAll(name) ? 4 : 8); if (t.job.about.empty()) t.job.about = fs::path(best->path).filename(); }
            }
            if (m.whole && !v && best && m.before.count(best->path)) v = std::clamp((m.before[best->path] + best->at) / m.total, 0., 1.), sure = std::accumulate(m.inputs.begin(), m.inputs.end(), 0, [](int k, const auto &q) { return k + q.second.moves; }) >= 4;
            if (m.whole && !v && m.total > 0) { const double r = bytesRead(h->pid) / m.total; if (r > 1.04) t.doubt = true; else if (r > .002) v = std::min(r, 1.), sure = now - t.since > 2; }
            if (v && !t.doubt && (!level || *v < *level)) level = v, steady = sure;   // in a pipe, the slowest reader
        }
        if (t.doubt) level.reset(), t.job.level.reset(), t.pace.clear();
        if (level && (steady || t.job.level)) {
            if (!t.job.level || *level > *t.job.level + 1e-4) t.moved = now;
            t.job.level = std::max(*level, t.job.level.value_or(0)); t.pace.push_back({now, *t.job.level}); while (t.pace.size() > 2 && now - t.pace.front().first > 40) t.pace.erase(t.pace.begin());
        }
        t.lastLook = now; t.job.left.reset(); double rate = 0;
        if (t.pace.size() > 8) { rate = (t.pace.back().second - t.pace.front().second) / (t.pace.back().first - t.pace.front().first); if (rate > 1e-6) t.job.left = (1 - *t.job.level) / rate; }
        t.job.state = now - t.moved > how_.stillAfter ? State::Still : t.job.level ? State::Filling : State::Running; if (t.job.state == State::Still) t.job.left.reset();
        if (t.job.aside) continue;
        if (!t.shown && t.job.age >= how_.patience) { if (t.job.level) t.shown = true; else if (t.active && t.job.state == State::Running && !takesKeys(lead.pid) && !shell(t.job.name)) t.shown = now - t.since > 4 && !serves(procs); else if (t.active && shell(t.job.name) && t.job.words.size() > 1) t.shown = now - t.since > 4 && !serves(procs); }
        if (now == t.checked && !t.job.level) { if (t.job.state == State::Still && t.shown && serves(procs)) t.job.aside = true; }
        if (t.shown) out.push_back(t.job);
    }
    for (auto i = tracks_.begin(); i != tracks_.end();) {
        if (alive.count(i->first)) { ++i; continue; }
        Track &t = i->second;
        if (t.shown && !t.job.aside) {
            // It may have moved on since the last look, so allow for the pace it was keeping.
            double at = t.job.level.value_or(0); if (t.pace.size() > 2) { const auto &a = t.pace[t.pace.size() > 12 ? t.pace.size() - 12 : 0], &b = t.pace.back(); if (b.first > a.first) at += 1.5 * (now - b.first) * (b.second - a.second) / (b.first - a.first); }
            // How a program ended cannot be seen from outside. Just short of full it may have been either, so neither is claimed.
            t.job.state = !t.job.level ? State::Over : at > .97 ? State::Full : at > .88 ? State::Over : State::Short; if (t.job.state == State::Full) t.job.level = 1; t.job.left.reset(); out.push_back(t.job);
        }
        i = tracks_.erase(i);
    }
    return out;
}

}
