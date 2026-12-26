#include "glass.hpp"
#include <algorithm>
#include <cmath>
#include <thread>

namespace ullage {
namespace {
struct V { float x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V unit(V a) { return a * (1 / std::sqrt(dot(a, a))); }
struct Rgb { float r = 0, g = 0, b = 0; };
Rgb operator+(Rgb a, Rgb b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
Rgb operator*(Rgb a, float s) { return {a.r * s, a.g * s, a.b * s}; }

// The glass is one unit tall, its foot at the origin. The eye looks slightly down on it.
struct Tracer {
    const Glass &g; const Picture &bg; float R, Ri, floor, surface, rs, wall; V eye; float zoom;
    Tracer(const Glass &gl, const Picture &b) : g(gl), bg(b) {
        R = gl.slim, Ri = R * .925f, floor = .075f, surface = floor + (.965f - floor) * std::clamp(gl.level, 0.f, 1.f); rs = .021f * std::sqrt(std::clamp(gl.stream, 0.f, 1.f)); wall = -R - .10f; eye = {0, 1.42f, 4.4f}; zoom = 4.4f;
    }
    void toScreen(V p, float &sx, float &sy) const { const float k = zoom / (eye.z - p.z), k0 = zoom / eye.z; sx = g.x + (p.x * k) * g.height; sy = g.table - ((p.y - eye.y) * k + eye.y * k0) * g.height; }
    V ray(float sx, float sy) const { return unit({(sx - g.x) / g.height, (g.table - sy) / g.height - eye.y, -zoom}); }
    enum { Air, Solid, Water };
    int medium(V p) const {
        const float r2 = p.x * p.x + p.z * p.z; if (g.bare) return p.y > 0 && r2 < rs * rs ? Water : Air; if (p.y < 0 || r2 > R * R || (p.y > 1 && r2 > rs * rs)) return Air;
        if (p.y >= floor && r2 < Ri * Ri) return p.y < surface || r2 < rs * rs ? Water : Air; if (p.y > 1) return r2 < rs * rs ? Water : Air; return Solid;
    }
    static constexpr float index[3] = {1.f, 1.50f, 1.333f};
    Rgb behind(V p) const {
        float sx, sy; toScreen(p, sx, sy); sx = std::clamp(sx - .5f, 0.f, float(bg.w) - 1.01f), sy = std::clamp(sy - .5f, 0.f, float(bg.h) - 1.01f); const int x = int(sx), y = int(sy), x1 = std::min(x + 1, bg.w - 1), y1 = std::min(y + 1, bg.h - 1); const float fx = sx - float(x), fy = sy - float(y);
        auto at = [&](int i, int j) { const uint32_t c = bg.px[size_t(j) * size_t(bg.w) + size_t(i)]; return Rgb{float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)}; };
        return (at(x, y) * (1 - fx) + at(x1, y) * fx) * (1 - fy) + (at(x, y1) * (1 - fx) + at(x1, y1) * fx) * fy;
    }
    // The room: a tall window to the left, a weaker one to the right, nothing else worth seeing.
    float room(V d) const {
        const float a = std::atan2(d.x, d.z); auto pane = [&](float mid, float half) { return std::clamp((half - std::fabs(a - mid)) * 14, 0.f, 1.f); };
        const float up = std::clamp((d.y + .25f) * 6, 0.f, 1.f) * std::clamp((.8f - d.y) * 6, 0.f, 1.f); return up * (pane(-1.05f, .20f) + pane(-.60f, .16f) + .45f * pane(1.25f, .12f)) + .05f;
    }
    // Where a ray that has left the glass ends up.
    Rgb world(V o, V d) const {
        float t = 1e9f; if (d.z < 0) t = (wall - o.z) / d.z; if (d.y < 0) { const float u = -o.y / d.y; if (u > 0 && u < t) t = u; }
        if (t < 1e8f) { const V p = o + d * t; if (p.y < 4 && std::fabs(p.x) < 6) return behind(p); }
        // Out of the front or the top: the unlit side of the room, in the colour of the wall.
        const Rgb w = behind({o.x * 3, 1.25f, wall}); const float l = room(d); const float m = g.dark ? 1.25f : .86f; return w * m + Rgb{255, 255, 255} * (l * (g.dark ? .5f : .8f));
    }
    static bool cylinder(V o, V d, float r, float y0, float y1, float &t, V &n) {
        const float a = d.x * d.x + d.z * d.z, b = o.x * d.x + o.z * d.z, c = o.x * o.x + o.z * o.z - r * r, q = b * b - a * c; if (q < 0 || a < 1e-9f) return false; const float s = std::sqrt(q); bool hit = false;
        for (float u : {(-b - s) / a, (-b + s) / a}) if (u > 1e-4f && u < t) { const V p = o + d * u; if (p.y >= y0 && p.y <= y1) { t = u, n = V{p.x, 0, p.z} * (1 / r); hit = true; break; } }
        return hit;
    }
    static bool disc(V o, V d, float y, float r0, float r1, float &t, V &n) { if (std::fabs(d.y) < 1e-7f) return false; const float u = (y - o.y) / d.y; if (u < 1e-4f || u >= t) return false; const V p = o + d * u; const float r2 = p.x * p.x + p.z * p.z; if (r2 < r0 * r0 || r2 > r1 * r1) return false; t = u, n = {0, 1, 0}; return true; }
    // `path` names the surfaces met, so neighbouring pixels that saw different things can be smoothed.
    struct Seen { unsigned path = 17; bool missed = false, wet = false; float above = -1, below = 9; };
    Rgb trace(V o, V d, Seen &s) const {
        unsigned &path = s.path; bool &missed = s.missed, &wet = s.wet;
        Rgb sum; float keep = 1; path = 17; missed = false; wet = false; Rgb tint{1, 1, 1};
        for (int step = 0; step < 14; ++step) {
            float t = 1e9f; V n; int id = 0; auto at = [&](bool hit, int k) { if (hit) id = k; };
            if (!g.bare) { at(cylinder(o, d, R, 0, 1, t, n), 1); at(cylinder(o, d, Ri, floor, 1, t, n), 2); at(disc(o, d, 0, 0, R, t, n), 3); at(disc(o, d, 1, Ri, R, t, n), 4); at(disc(o, d, floor, 0, Ri, t, n), 5); if (g.level > .002f) at(disc(o, d, surface, 0, Ri, t, n), 6); }
            if (rs > 0) at(cylinder(o, d, rs, g.bare ? 0 : surface, 4.f, t, n), 7);
            if (!id) { if (!step) missed = true; const Rgb w = world(o, d); return sum + Rgb{w.r * tint.r, w.g * tint.g, w.b * tint.b} * keep; }
            path = path * 31 + unsigned(id); wet |= id >= 6; const V p = o + d * t; const int from = medium(p - d * 2e-4f), to = medium(p + d * 2e-4f); if (from == Water || to == Water) s.above = std::max(s.above, p.y); if (!g.bare && (from == Air || to == Air) && p.x * p.x + p.z * p.z < (Ri + .002f) * (Ri + .002f) && p.y > floor - .002f && p.y < 1.002f) s.below = std::min(s.below, p.y);
            if (from == Water) { const float f = std::exp(-t * .30f); tint.r *= .55f + .45f * f; tint.g *= .90f + .10f * f; } else if (from == Solid) { const float f = std::exp(-t * .8f); tint.r *= .80f + .20f * f, tint.b *= .92f + .08f * f; }
            if (id == 6) { // ripples spread from where the stream lands
                const float r = std::sqrt(p.x * p.x + p.z * p.z) + 1e-4f, a = (.004f + .055f * g.stream * std::exp(-r * 5)) * std::sin(r * 95 - g.time * 17) + .012f * g.stream * std::sin(r * 41 - g.time * 9); const float edge = std::pow(r / Ri, 24.f) * .7f; n = unit({(a - edge) * p.x / r, 1, (a - edge) * p.z / r}); }
            if (id == 7) { const float w = .10f * std::sin(p.y * 46 + g.time * 31) + .06f * std::sin(p.y * 90 + g.time * 47); n = unit({n.x, w, n.z}); }
            if (from == to) { o = p + d * 3e-4f; continue; }
            float c = dot(d, n); if (c > 0) n = n * -1; else c = -c; const float e = index[from] / index[to], k = 1 - e * e * (1 - c * c);
            const V mirror = d + n * (2 * c);
            if (k < 0) { d = unit(mirror); o = p + d * 3e-4f; continue; }
            const float ct = std::sqrt(k), rsn = (index[from] * c - index[to] * ct) / (index[from] * c + index[to] * ct), rp = (index[from] * ct - index[to] * c) / (index[from] * ct + index[to] * c), f = std::min(1.f, .5f * (rsn * rsn + rp * rp));
            if (from == Air || step < 3) { const float l = (room(mirror) + (id == 7 && g.dark ? .16f : 0)) * f * keep * (g.dark ? 1150.f : 900.f); sum = sum + Rgb{l, l, l * 1.02f}; }
            keep *= 1 - f; if (keep < .02f) return sum; d = unit(d * e + n * (e * c - ct)); o = p + d * 3e-4f;
        }
        return sum + behind(o) * (keep * .6f);
    }
};
uint32_t pack(Rgb c) { auto b = [](float v) { return uint32_t(std::clamp(v + .5f, 0.f, 255.f)); }; return 0xff000000u | b(c.r) << 16 | b(c.g) << 8 | b(c.b); }
}

Box bounds(const Glass &g, int w, int h) {
    const float half = g.bare ? g.height * .03f + 3 : g.height * g.slim * 1.12f + 3; Box b; b.x = std::clamp(int(g.x - half), 0, w); b.w = std::clamp(int(g.x + half) + 1, 0, w) - b.x;
    b.y = 0; b.h = std::clamp(int(g.table + g.height * .14f) + 3, 0, h) - b.y; return b;
}

void draw(const Glass &g, const Picture &bg, Canvas &c, int threads) {
    const Tracer tr(g, bg); const Box b = bounds(g, bg.w, bg.h); if (b.w <= 0 || b.h <= 0) { c.box = b; return; }
    const size_t n = size_t(b.w) * size_t(b.h); const Glass &o = c.last;
    const bool whole = c.on != &bg || c.px.size() != n || c.box.x != b.x || c.box.w != b.w || o.x != g.x || o.table != g.table || o.height != g.height || o.bare != g.bare || o.dark != g.dark || o.slim != g.slim || (o.stream > 0) != (g.stream > 0) || (o.level <= .002f) != (g.level <= .002f);
    c.box = b, c.on = &bg, c.last = g; if (whole) c.px.assign(n, 0), c.wet.assign(n, 1), c.path.assign(n, 0), c.above.assign(n, -1), c.below.assign(n, 9);
    const float mid = g.x - float(b.x), reach = g.height * .034f; float sx, sy; tr.toScreen({0, tr.surface, tr.R}, sx, sy); const int foot = int(sy) - b.y;
    std::vector<uint8_t> todo(n), change(n); for (size_t i = 0; i < n; ++i) change[i] = whole || c.wet[i] || tr.surface <= c.above[i] + 2e-3f || tr.surface >= c.below[i] - 2e-3f;
    for (int y = 0; y < b.h; ++y) for (int x = 0; x < b.w; ++x) { const size_t i = size_t(y) * size_t(b.w) + size_t(x); todo[i] = change[i] || (x && change[i - 1]) || (x + 1 < b.w && change[i + 1]) || (y && change[i - size_t(b.w)]) || (y + 1 < b.h && change[i + size_t(b.w)]) || (g.stream > 0 && y < foot && std::fabs(float(x) - mid) < reach); }
    std::vector<Rgb> col(n); threads = std::max(1, threads);
    auto split = [&](auto &&f) { std::vector<std::jthread> pool; for (int k = 1; k < threads; ++k) pool.emplace_back([&, k] { for (int y = k; y < b.h; y += threads) f(y); }); for (int y = 0; y < b.h; y += threads) f(y); };
    split([&](int y) { for (int x = 0; x < b.w; ++x) { const size_t i = size_t(y) * size_t(b.w) + size_t(x); if (!todo[i]) continue; Tracer::Seen q; col[i] = tr.trace(tr.eye, tr.ray(float(b.x + x) + .5f, float(b.y + y) + .5f), q); c.path[i] = q.missed ? 0 : q.path, c.wet[i] = q.wet, c.above[i] = q.above, c.below[i] = q.below; } });
    split([&](int y) { for (int x = 0; x < b.w; ++x) {
        const size_t i = size_t(y) * size_t(b.w) + size_t(x); if (!todo[i]) continue; const unsigned p = c.path[i]; auto differs = [&](size_t k) { return c.path[k] != p; };
        const bool edge = (x && differs(i - 1)) || (x + 1 < b.w && differs(i + 1)) || (y && differs(i - size_t(b.w))) || (y + 1 < b.h && differs(i + size_t(b.w)));
        if (!edge && !p) { c.px[i] = bg.px[size_t(b.y + y) * size_t(bg.w) + size_t(b.x + x)]; continue; } Rgb v = col[i];
        // While water moves, four samples are plenty; a still glass gets eight.
        if (edge) { v = {}; static constexpr float at[8][2] = {{.06f, .56f}, {.56f, .94f}, {.44f, .31f}, {.94f, .44f}, {.19f, .06f}, {.31f, .81f}, {.69f, .19f}, {.81f, .69f}}; const int most = g.stream > 0 && c.wet[i] ? 3 : 8; for (int k = 0; k < most; ++k) { Tracer::Seen q; Rgb u = tr.trace(tr.eye, tr.ray(float(b.x + x) + at[k][0], float(b.y + y) + at[k][1]), q); c.wet[i] |= q.wet, c.above[i] = std::max(c.above[i], q.above), c.below[i] = std::min(c.below[i], q.below); v = v + Rgb{std::min(u.r, 255.f), std::min(u.g, 255.f), std::min(u.b, 255.f)}; } v = v * (1.f / float(most)); }
        c.px[i] = pack(v);
    } });
}
}
