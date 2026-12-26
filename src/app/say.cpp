#include "say.hpp"
#include <cmath>
#include <filesystem>
namespace ullage {
namespace {
size_t next(const std::string &s, size_t i) { ++i; while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i; return i; }
// File names can hold line breaks and broken text. What is shown never does.
std::string clean(const std::string &s) {
    std::string t; for (size_t i = 0; i < s.size();) { const auto c = static_cast<unsigned char>(s[i]); const size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        bool good = n && i + n <= s.size(); for (size_t k = 1; good && k < n; ++k) good = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80; if (good && n > 2) { const auto d = static_cast<unsigned char>(s[i + 1]); good = !(c == 0xE0 && d < 0xA0) && !(c == 0xED && d > 0x9F) && !(c == 0xF0 && d < 0x90) && !(c == 0xF4 && d > 0x8F); }
        if (!good) { t += '?'; ++i; } else if (c < 0x20 || c == 0x7F) { t += ' '; ++i; } else { t.append(s, i, n); i += n; } }
    return t;
}
std::string count(long n, const char *one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }
std::string span(double s) { const long m = std::lround(s / 60); if (s < 50) return "less than a minute"; if (m < 60) return count(std::max(1L, m), "minute"); const long h = m / 60, r = (m % 60 + 5) / 10 * 10; if (r == 60) return count(h + 1, "hour"); return count(h, "hour") + (r && h < 10 ? " " + count(r, "minute") : ""); }
}
std::string shorten(const std::string &s, size_t most) {
    std::vector<size_t> at; for (size_t i = 0; i < s.size(); i = next(s, i)) at.push_back(i); if (at.size() <= most) return s;
    const size_t tail = most * 2 / 5, head = most - 1 - tail; return s.substr(0, at[head]) + "\u2026" + s.substr(at[at.size() - tail]);
}
static std::string rawTitle(const Job &j) {
    if (!j.about.empty()) return j.about; std::string t = j.name; const bool interpreter = t.rfind("python", 0) == 0 || t == "node" || t == "perl" || t == "ruby" || t == "bash" || t == "sh";
    for (size_t i = 1; i < j.words.size(); ++i) { const std::string &w = j.words[i]; if (w.empty()) continue; if (w[0] == '-') { if (interpreter) break; continue; } if (interpreter) return std::filesystem::path(w).filename(); if (w.size() <= 14 && w.find_first_of("/=.: ") == std::string::npos) t += " " + w; break; }
    return t;
}
std::string title(const Job &j) { return clean(rawTitle(j)); }
std::string source(const Job &j) { std::string s = title(j).rfind(j.name, 0) == 0 && j.about.empty() ? "" : j.name; const std::string f = std::filesystem::path(j.folder).filename(); if (!f.empty()) s += (s.empty() ? "in " : ", in ") + f; if (!s.empty() && s.rfind("in ", 0) == 0) s[0] = 'I'; return clean(s); }
std::string fullness(double l) { return l < .06 ? "just begun" : l < .2 ? "a little in" : l < .42 ? "about a third full" : l < .58 ? "about half full" : l < .72 ? "about two thirds full" : l < .9 ? "mostly full" : "nearly full"; }
std::string status(const Job &j, double since) {
    const std::string ago = since < 50 ? "" : " " + span(since) + " ago";
    switch (j.state) {
    case State::Full: return "Finished" + ago;
    case State::Short: return "Stopped early" + ago;
    case State::Over: return "Ended" + ago;
    case State::Still: return j.level ? "Not moving" : "Quiet, end unknown";
    case State::Running: return "Running, end unknown";
    case State::Filling: break;
    }
    if (!j.left) { std::string f = j.level ? fullness(*j.level) : "just begun"; f[0] = char(toupper(f[0])); return f; } if (*j.left < 15) return "Nearly there"; return (*j.left < 50 ? std::string("Under a minute") : "About " + span(*j.left)) + " left";
}
}
