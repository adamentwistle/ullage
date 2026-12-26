// Ullage: long jobs, heard as glasses of water being filled.
#include <gtk/gtk.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include "../glass.hpp"
#include "../score.hpp"
#include "../watch.hpp"
#include "say.hpp"
#include "sound.hpp"

using namespace ullage;
using std::string; using std::vector;

namespace {

constexpr int kShelf = 5;          // glasses that fit side by side
constexpr int kPractice = -1;      // the glass poured on request, which is no job at all
const char *kFace = "Noto Sans";

const char *kSheet = R"(
window.ullage { background: @wall; color: @ink; font-family: 'Noto Sans'; }
.ullage-name { font-weight: 700; font-size: 17px; } .ullage-how { font-weight: 700; font-size: 20px; } .ullage-from { font-size: 15px; }
.several .ullage-how { font-weight: 400; font-size: 16px; } .chosen .ullage-name { text-decoration: underline; }
.ullage-glass { background: none; border: none; box-shadow: none; padding: 4px 12px; border-radius: 6px; color: @ink; min-width: 0; }
.ullage-glass:focus-visible { outline: 3px solid @ink; outline-offset: -3px; }
.ullage-notice { background: @ink; color: @wall; font-size: 15px; padding: 9px 16px; border-radius: 6px; margin: 14px; }
.ullage-head { font-weight: 900; font-size: 58px; } .ullage-lead { font-size: 23px; font-weight: 700; } .ullage-body { font-size: 16px; }
button.ullage-do { background: @ink; color: @wall; font-size: 17px; font-weight: 700; padding: 10px 20px; border: 2px solid @ink; border-radius: 6px; box-shadow: none; }
button.ullage-do.plain { background: transparent; color: @ink; } button.ullage-do:hover { opacity: .85; }
button.ullage-do:focus-visible { outline: 3px solid @ink; outline-offset: 3px; }
.ullage-menu > button { background: @wall; color: @ink; border: none; box-shadow: none; font-size: 15px; font-weight: 700; padding: 6px 12px; }
.ullage-menu > button:focus-visible, .ullage-menu > button:checked { outline: 2px solid @ink; }
.small .ullage-glass { padding: 4px 2px; } .small .ullage-head { font-size: 38px; } .small .ullage-lead { font-size: 19px; } .small .ullage-body { font-size: 14px; } .small .ullage-words { margin: 0 24px 16px 24px; border-spacing: 9px; } .small button.ullage-do { font-size: 15px; padding: 7px 15px; }
.large .ullage-name { font-size: 25px; } .large .ullage-how { font-size: 30px; } .large .several .ullage-how { font-size: 23px; } .large .ullage-from { font-size: 21px; } .large .ullage-body { font-size: 21px; } .large .ullage-lead { font-size: 32px; } .large .ullage-head { font-size: 96px; } .large .ullage-notice, .large .ullage-menu > button { font-size: 19px; } .large button.ullage-do { font-size: 21px; }
.ullage-words { margin: 28px; border-spacing: 14px; }
.ullage-scroll, .ullage-scroll viewport { background: transparent; }
popover.ullage-pop { font-family: 'Noto Sans'; font-size: 15px; } popover.ullage-pop > arrow { background: @wall; border-color: @ink; }
popover.ullage-pop > contents { background: @wall; color: @ink; border: 2px solid @ink; border-radius: 8px; padding: 14px; } popover.ullage-pop label.title { font-weight: 700; }
popover.ullage-pop radio { border: 2px solid @ink; background: transparent; box-shadow: none; color: transparent; -gtk-icon-source: none; min-width: 14px; min-height: 14px; }
popover.ullage-pop radio:checked { background-image: radial-gradient(circle, @ink 45%, transparent 52%); }
popover.ullage-pop checkbutton { outline: none; border-radius: 4px; padding: 3px 5px; } popover.ullage-pop checkbutton:focus-visible, popover.ullage-pop scale:focus-visible > trough { outline: 2px solid @ink; outline-offset: -2px; }
popover.ullage-pop scale trough { background: alpha(@ink, .3); } popover.ullage-pop scale trough highlight, popover.ullage-pop scale highlight { background: @ink; border-color: @ink; } popover.ullage-pop slider { background: @ink; border: none; box-shadow: none; }
tooltip { background: #000000; color: #ffffff; font-family: 'Noto Sans'; }
)";

struct Look { unsigned wall, ink, table; };
constexpr Look kLight{0xF4C430, 0x14306B, 0xE3B01F}, kDark{0x10244A, 0xF4C430, 0x0B1A37};

struct Stand {
    Job job; double shown = 0, aim = 0, moved = 0, ended = 0, pouredAt = -1e9, flow = 0; bool put = false;
    GtkWidget *button{}, *box{}, *name{}, *how{}, *from{};
    GdkTexture *texture{}; graphene_rect_t where{}; string drawn;     // what the texture shows
};
struct Frame { int id; Glass glass; string key; };
struct Drawn { int id; Box box; GBytes *bytes; string key; };

double clockNow() { return double(g_get_monotonic_time()) / 1e6; }

struct App {
    GtkApplication *app{}; GtkWindow *window{}; GtkWidget *shelf{}, *notice{}, *welcome{}, *idle{}, *menu{}; GtkCssProvider *css{};
    bool agreed = false, dark = false, still = false; string appearance = "system"; double volume = .6; Manner manner = Manner::NowAndThen;
    std::map<int, Stand> stands; vector<int> order; int chosen = 0, playing = 0; Phrase phrase; Score score; std::unique_ptr<Sound> sound;
    double practice = -1; guint tick = 0, noticeLater = 0;
    struct Undo { string what; std::function<void()> back; }; vector<Undo> undo;
    // scenery
    std::shared_ptr<Picture> behind; GdkTexture *scenery{}, *nextScenery{}; string sceneryKey; double scale = 1, sceneryScale = 1;
    // the painter
    std::thread painter; std::mutex m; std::condition_variable cv; vector<Frame> work; std::shared_ptr<Picture> workBehind; bool painting = false, fresh = false, quit = false;
    // the watcher
    std::thread watcher; std::atomic<bool> watching{false}; std::mutex wm; std::condition_variable wcv; bool wquit = false;
} *self;

const Look &look() { return self->dark ? kDark : kLight; }

// ---- settings ----

string configPath() { return string(g_get_user_config_dir()) + "/ullage/settings.ini"; }
void loadSettings() {
    g_autoptr(GKeyFile) k = g_key_file_new(); if (!g_key_file_load_from_file(k, configPath().c_str(), G_KEY_FILE_NONE, nullptr)) return;
    self->agreed = g_key_file_get_boolean(k, "ullage", "agreed", nullptr);
    g_autofree char *how = g_key_file_get_string(k, "ullage", "sound", nullptr), *a = g_key_file_get_string(k, "ullage", "appearance", nullptr);
    if (how) self->manner = !g_strcmp0(how, "near-the-end") ? Manner::NearTheEnd : !g_strcmp0(how, "silent") ? Manner::Silent : Manner::NowAndThen;
    if (a && (!g_strcmp0(a, "light") || !g_strcmp0(a, "dark"))) self->appearance = a;
    g_autoptr(GError) e = nullptr; const double v = g_key_file_get_double(k, "ullage", "volume", &e); if (!e && v >= 0 && v <= 1) self->volume = v;
}
void say(const string &text);
void saveSettings() {
    g_autoptr(GKeyFile) k = g_key_file_new(); g_key_file_set_boolean(k, "ullage", "agreed", self->agreed);
    g_key_file_set_string(k, "ullage", "sound", self->manner == Manner::NearTheEnd ? "near-the-end" : self->manner == Manner::Silent ? "silent" : "now-and-then");
    g_key_file_set_string(k, "ullage", "appearance", self->appearance.c_str()); g_key_file_set_double(k, "ullage", "volume", self->volume);
    const string p = configPath(); g_autofree char *dir = g_path_get_dirname(p.c_str()); g_mkdir_with_parents(dir, 0700); g_autoptr(GError) e = nullptr; if (!g_key_file_save_to_file(k, p.c_str(), &e)) { g_info("settings not saved: %s", e->message); say("That works for now, but it could not be saved for next time."); }
}

// ---- the picture ----

void colour(cairo_t *c, unsigned v, double a = 1) { cairo_set_source_rgba(c, (v >> 16 & 255) / 255., (v >> 8 & 255) / 255., (v & 255) / 255., a); }

void words();
struct Plan { double w = 0, h = 0, line = 0, foot = 0, tall = 0, column = 0, left = 0; };
bool atWelcome() { return !self->agreed; }
vector<int> onShelf() { vector<int> v; for (int id : self->order) if (!self->stands[id].put) v.push_back(id); if (v.size() > size_t(kShelf)) v.resize(size_t(kShelf)); return v; }
bool roomForWords(double w) { return w >= 820; }

Plan plan(double w, double h) {
    Plan p; p.w = w, p.h = h; const size_t n = std::max<size_t>(1, onShelf().size()); const bool waiting = !atWelcome() && onShelf().empty(); const double captions = std::max(std::clamp(h * .17, 78., 190.), waiting ? (w < 600 ? 128. : 104.) : 0.);
    p.foot = h - captions - 14; p.column = std::min(w / double(n), std::max(460., h * .6)); p.left = (w - p.column * double(n)) / 2;
    p.tall = std::max(60., std::min({(p.foot - 26) * .84, p.column * .72 / .49, 1200.})); p.line = p.foot - p.tall * .115; return p;
}
double middle(const Plan &p, size_t i) {
    if (atWelcome() || onShelf().empty()) return atWelcome() ? p.w * .25 : p.w * .5;
    return p.left + p.column * (double(i) + .5) - (onShelf().size() == 1 ? p.w * .06 : 0);
}

string wallWord() { if (atWelcome()) return ""; if (self->practice >= 0) return "practice"; const auto s = onShelf(); if (s.empty()) return "nothing yet"; auto i = self->stands.find(self->chosen); return i == self->stands.end() || i->second.put ? title(self->stands[s.front()].job) : title(i->second.job); }

void paintScenery(int w, int h, double scale) {
    const Plan p = plan(w, h); const string word = shorten(wallWord(), 20); const auto ids = onShelf(); const Look &l = look();
    string key = word + "|" + std::to_string(w) + "x" + std::to_string(h) + "@" + std::to_string(scale) + (self->dark ? "d" : "l") + (atWelcome() ? "w" : "") + (self->practice >= 0 ? "p" : ""); for (int id : ids) { const State s = self->stands[id].job.state; key += "," + std::to_string(!self->stands[id].job.level && s != State::Full && s != State::Short); }
    if (key == self->sceneryKey) return; self->sceneryKey = key; self->scale = scale;
    const int W = std::max(1, int(std::ceil(w * scale))), H = std::max(1, int(std::ceil(h * scale)));
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H); cairo_t *c = cairo_create(s); cairo_scale(c, scale, scale); colour(c, l.wall); cairo_paint(c);
    if (!word.empty()) {
        PangoLayout *t = pango_cairo_create_layout(c); PangoFontDescription *f = pango_font_description_from_string((string(kFace) + " Black").c_str()); pango_font_description_set_absolute_size(f, 200 * PANGO_SCALE); pango_layout_set_font_description(t, f); pango_layout_set_text(t, word.c_str(), -1);
        PangoRectangle r; pango_layout_get_extents(t, &r, nullptr); const double wide = double(r.width) / PANGO_SCALE, size = std::min(200 * p.w * .93 / wide, p.tall * .56); pango_font_description_set_absolute_size(f, size * PANGO_SCALE); pango_layout_set_font_description(t, f); pango_layout_get_extents(t, &r, nullptr);
        // The word stands where the water will cross it: its middle a little under half way up the glass.
        const double x = (p.w - double(r.width) / PANGO_SCALE) / 2 - double(r.x) / PANGO_SCALE, base = p.foot - p.tall * .40 + size * .27; colour(c, l.ink); cairo_move_to(c, x, base - double(pango_layout_get_baseline(t)) / PANGO_SCALE); pango_cairo_show_layout(c, t); g_object_unref(t); pango_font_description_free(f);
    }
    colour(c, l.table); cairo_rectangle(c, 0, p.line, w, h - p.line); cairo_fill(c);
    const size_t n = std::max<size_t>(1, ids.size()); const bool narrowWelcome = atWelcome() && !roomForWords(w);
    for (size_t i = 0; i < n && !narrowWelcome; ++i) {
        const double x = middle(p, i); const State st = i < ids.size() ? self->stands[ids[i]].job.state : State::Filling; const bool bare = i < ids.size() && !self->stands[ids[i]].job.level && st != State::Full && st != State::Short;
        cairo_save(c);
        if (bare) { // the hole the water runs away through
            cairo_translate(c, x, p.foot); cairo_scale(c, p.tall * .095, p.tall * .026); cairo_arc(c, 0, 0, 1, 0, 2 * G_PI); colour(c, self->dark ? 0x030814 : 0x7A5A08); cairo_fill(c); cairo_arc(c, 0, .22, .86, 0, 2 * G_PI); colour(c, self->dark ? 0x060E20 : 0x5E4405); cairo_fill(c);
        } else {
            cairo_pattern_t *q = cairo_pattern_create_radial(0, 0, 0, 0, 0, 1); cairo_pattern_add_color_stop_rgba(q, 0, 0, 0, 0, .42); cairo_pattern_add_color_stop_rgba(q, .55, 0, 0, 0, .22); cairo_pattern_add_color_stop_rgba(q, 1, 0, 0, 0, 0);
            cairo_translate(c, x + p.tall * .09, p.foot + p.tall * .006); cairo_scale(c, p.tall * .41, p.tall * .057); cairo_set_source(c, q); cairo_paint(c); cairo_pattern_destroy(q);
        }
        cairo_restore(c);
    }
    cairo_destroy(c); cairo_surface_flush(s); auto pic = std::make_shared<Picture>(); pic->w = W, pic->h = H; pic->px.resize(size_t(W) * size_t(H)); const auto *d = cairo_image_surface_get_data(s); const int stride = cairo_image_surface_get_stride(s); for (int y = 0; y < H; ++y) memcpy(pic->px.data() + size_t(y) * size_t(W), d + y * stride, size_t(W) * 4); cairo_surface_destroy(s);
    self->behind = pic; g_clear_object(&self->nextScenery); g_autoptr(GBytes) b = g_bytes_new(pic->px.data(), pic->px.size() * 4); self->nextScenery = gdk_memory_texture_new(W, H, GDK_MEMORY_DEFAULT, b, size_t(W) * 4);
}

void painted(vector<Drawn> &&done, const std::shared_ptr<Picture> &on) {
    self->painting = false; if (on == self->behind && self->nextScenery) { g_clear_object(&self->scenery); self->scenery = self->nextScenery, self->nextScenery = nullptr; self->sceneryScale = self->scale; }
    for (Drawn &d : done) { auto i = self->stands.find(d.id); if (i != self->stands.end() && on == self->behind && d.box.w > 0) { Stand &s = i->second; g_clear_object(&s.texture); s.texture = gdk_memory_texture_new(d.box.w, d.box.h, GDK_MEMORY_DEFAULT, d.bytes, size_t(d.box.w) * 4); const float k = float(self->scale); graphene_rect_init(&s.where, float(d.box.x) / k, float(d.box.y) / k, float(d.box.w) / k, float(d.box.h) / k); s.drawn = d.key; } g_bytes_unref(d.bytes); }
    if (self->shelf) gtk_widget_queue_draw(self->shelf);
}
void paintLoop() {
    std::map<int, Canvas> kept; std::shared_ptr<Picture> last; for (;;) {
        vector<Frame> work; std::shared_ptr<Picture> on; { std::unique_lock l(self->m); self->cv.wait(l, [] { return self->quit || self->fresh; }); if (self->quit) return; self->fresh = false; work.swap(self->work); on = self->workBehind; }
        if (on != last) kept.clear(), last = on;
        auto *done = new std::pair<vector<Drawn>, std::shared_ptr<Picture>>({}, on); const int threads = std::clamp(int(std::thread::hardware_concurrency()) / 4, 1, 4);
        for (const Frame &f : work) { Canvas &c = kept[f.id]; draw(f.glass, *on, c, threads); done->first.push_back({f.id, c.box, g_bytes_new(c.px.data(), c.px.size() * 4), f.key}); }
        g_idle_add_once([](gpointer p) { auto *d = static_cast<std::pair<vector<Drawn>, std::shared_ptr<Picture>> *>(p); painted(std::move(d->first), d->second); delete d; }, done);
    }
}

// Asks for new pictures of the glasses that have changed. Water that is not moving costs nothing.
void refresh(double now) {
    static double drew = 0; if (now - drew < .08) return;
    if (!self->shelf || self->painting || !gtk_widget_get_mapped(self->shelf)) return; const int w = gtk_widget_get_width(self->shelf), h = gtk_widget_get_height(self->shelf); if (w < 2 || h < 2) return;
    GdkSurface *su = gtk_native_get_surface(gtk_widget_get_native(self->shelf)); paintScenery(w, h, su ? gdk_surface_get_scale(su) : 1); const Plan p = plan(w, h); vector<Frame> work; auto ids = onShelf();
    if (ids.empty() || atWelcome()) { ids = {kPractice}; if (atWelcome() && !roomForWords(w)) ids.clear(); }
    for (size_t i = 0; i < ids.size(); ++i) {
        Stand &s = self->stands[ids[i]]; Glass g; const float k = float(self->scale); g.x = float(middle(p, i)) * k, g.table = float(p.foot) * k, g.height = float(p.tall) * k, g.dark = self->dark; const State st = s.job.state;
        g.bare = ids[i] != kPractice && !s.job.level && st != State::Full && st != State::Short; g.level = float(s.shown); double flow = s.flow; if (g.bare) flow = st == State::Running ? .55 : 0;
        const bool moving = flow > .01 && !self->still && (!g.bare || self->playing == ids[i]); g.stream = float(flow > .01 ? flow : 0); g.time = moving ? float(std::fmod(now, 1000)) : 0;
        char key[160]; snprintf(key, sizeof key, "%p %.1f %.1f %.1f %.0f %d %.2f %.2f", static_cast<void *>(self->behind.get()), double(g.x), double(g.table), double(g.height), double(g.level) * p.tall * self->scale, g.bare, double(g.stream), double(g.time)); if (s.drawn == key) continue; work.push_back({ids[i], g, key});
    }
    if (work.empty() && !self->nextScenery) return; self->painting = true; drew = now; { std::lock_guard l(self->m); self->fresh = true; self->work = std::move(work); self->workBehind = self->behind; } self->cv.notify_one();
}

// ---- the shelf, a widget that holds the glasses ----

struct ShelfClass { GtkWidgetClass parent; }; struct Shelf { GtkWidget parent; };
G_DEFINE_TYPE(Shelf, shelf, GTK_TYPE_WIDGET)
void shelfSnapshot(GtkWidget *w, GtkSnapshot *s) {
    graphene_rect_t all; const float W = float(gtk_widget_get_width(w)), H = float(gtk_widget_get_height(w)); graphene_rect_init(&all, 0, 0, W, H);
    if (self->scenery) { graphene_rect_t r; graphene_rect_init(&r, 0, 0, float(gdk_texture_get_width(self->scenery) / self->sceneryScale), float(gdk_texture_get_height(self->scenery) / self->sceneryScale)); gtk_snapshot_push_clip(s, &all); gtk_snapshot_append_texture(s, self->scenery, &r); gtk_snapshot_pop(s); }
    auto ids = onShelf(); if (ids.empty() || atWelcome()) ids = {kPractice}; if (atWelcome() && !roomForWords(W)) ids.clear();
    for (int id : ids) { const Stand &t = self->stands[id]; if (t.texture) gtk_snapshot_append_texture(s, t.texture, &t.where); }
    for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) gtk_widget_snapshot_child(w, c, s);
}
void put(GtkWidget *c, double x, double y, double w, double h) { int least = 0, natural = 0; gtk_widget_measure(c, GTK_ORIENTATION_HORIZONTAL, -1, &least, &natural, nullptr, nullptr); w = std::max(w, double(least)); gtk_widget_measure(c, GTK_ORIENTATION_VERTICAL, int(w), &least, &natural, nullptr, nullptr); GtkAllocation a{int(x), int(y), int(w), std::max(int(h), least)}; gtk_widget_size_allocate(c, &a, -1); }
void shelfAllocate(GtkWidget *, int w, int h, int) {
    // Type follows the size of the room. Classes are changed outside of layout.
    static int was = -1; const int now = (h < 620 || w < 460 ? 1 : 0) + (h > 1050 && w > 1300 ? 2 : 0); if (now != was) was = now, g_idle_add_once([](gpointer p) { const int k = GPOINTER_TO_INT(p); GtkWidget *win = GTK_WIDGET(self->window); if (k & 1) gtk_widget_add_css_class(win, "small"); else gtk_widget_remove_css_class(win, "small"); if (k & 2) gtk_widget_add_css_class(win, "large"); else gtk_widget_remove_css_class(win, "large"); words(); }, GINT_TO_POINTER(now));
    const Plan p = plan(w, h); const auto ids = onShelf();
    for (auto &[id, s] : self->stands) { if (!s.button) continue; const auto i = std::find(ids.begin(), ids.end(), id); const bool seen = i != ids.end() && !atWelcome(); gtk_widget_set_child_visible(s.button, seen); if (!seen) continue;
        const double x = middle(p, size_t(i - ids.begin())), half = std::min(p.column / 2 - 4, std::max(p.tall * .3, 170.)); const int drop = int(p.tall * 1.06 + p.tall * .072 + 5); if (gtk_widget_get_margin_top(s.box) != drop) gtk_widget_set_margin_top(s.box, drop); put(s.button, x - half, p.foot - p.tall * 1.06, half * 2, h - 8 - (p.foot - p.tall * 1.06)); }
}
void shelfMeasure(GtkWidget *w, GtkOrientation o, int, int *least, int *natural, int *, int *) { for (GtkWidget *c = gtk_widget_get_first_child(w); c; c = gtk_widget_get_next_sibling(c)) { int a, b; gtk_widget_measure(c, o, -1, &a, &b, nullptr, nullptr); } *least = o == GTK_ORIENTATION_HORIZONTAL ? 340 : 380, *natural = o == GTK_ORIENTATION_HORIZONTAL ? 1000 : 680; }
void shelfDispose(GObject *o) { while (GtkWidget *c = gtk_widget_get_first_child(GTK_WIDGET(o))) gtk_widget_unparent(c); G_OBJECT_CLASS(shelf_parent_class)->dispose(o); }
void shelf_class_init(ShelfClass *k) { auto *w = GTK_WIDGET_CLASS(k); w->snapshot = shelfSnapshot, w->size_allocate = shelfAllocate, w->measure = shelfMeasure; G_OBJECT_CLASS(k)->dispose = shelfDispose; gtk_widget_class_set_accessible_role(w, GTK_ACCESSIBLE_ROLE_GROUP); }
void shelf_init(Shelf *) {}

// ---- words on screen ----

void say(const string &text) {
    gtk_label_set_text(GTK_LABEL(self->notice), text.c_str()); gtk_widget_set_visible(self->notice, TRUE); gtk_accessible_announce(GTK_ACCESSIBLE(self->notice), text.c_str(), GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM);
    g_clear_handle_id(&self->noticeLater, g_source_remove); self->noticeLater = g_timeout_add_seconds(6, [](gpointer) -> gboolean { self->noticeLater = 0; gtk_widget_set_visible(self->notice, FALSE); return G_SOURCE_REMOVE; }, nullptr);
}
void setText(GtkWidget *l, const string &s) { if (s != gtk_label_get_text(GTK_LABEL(l))) gtk_label_set_text(GTK_LABEL(l), s.c_str()); }

void words() {
    const double now = clockNow(); const auto ids = onShelf(); size_t live = 0; for (int id : self->order) live += !self->stands[id].put; const size_t more = live - std::min(live, ids.size());
    for (int id : ids) { Stand &s = self->stands[id]; const bool quiet = self->score.hushed(id); const string t = title(s.job), how = status(s.job, s.ended ? now - s.ended : 0), from = source(s.job) + (quiet ? (source(s.job).empty() ? "Hushed" : ", hushed") : "");
        setText(s.name, t); setText(s.how, how); setText(s.from, from); gtk_widget_set_visible(s.name, ids.size() > 1 || g_utf8_strlen(t.c_str(), -1) > 20); gtk_widget_set_visible(s.from, !from.empty() && plan(gtk_widget_get_width(self->shelf), gtk_widget_get_height(self->shelf)).column > 150); if (id == self->chosen && ids.size() > 1) gtk_widget_add_css_class(s.box, "chosen"); else gtk_widget_remove_css_class(s.box, "chosen"); if (ids.size() > 1) gtk_widget_add_css_class(s.box, "several"); else gtk_widget_remove_css_class(s.box, "several");
        const string spoken = t + ". " + how + (s.job.level && s.job.state == State::Filling ? ", " + fullness(*s.job.level) : "") + ". " + from; gtk_accessible_update_property(GTK_ACCESSIBLE(s.button), GTK_ACCESSIBLE_PROPERTY_LABEL, spoken.c_str(), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, "Press to hear it now", -1); }
    gtk_widget_set_visible(self->idle, self->agreed && ids.empty()); gtk_widget_set_visible(self->welcome, !self->agreed);
    static size_t told = 0; if (more != told && more) say("And " + std::to_string(more) + (more == 1 ? " more job" : " more jobs") + " off the end of the shelf."); told = more;
}

void choose(int id) { if (self->chosen == id) return; self->chosen = id; words(); }

// ---- what is heard ----

void hear(const Heard &h) { self->playing = h.id, self->phrase = h.phrase; auto i = self->stands.find(h.id); if (i != self->stands.end()) i->second.pouredAt = clockNow(); self->sound->play(h.phrase); }
void hearNow(int id) { auto i = self->stands.find(id); if (i == self->stands.end()) return; choose(id); if (auto h = self->score.ask(clockNow(), i->second.job)) hear(*h); if (self->sound->failed()) say("No sound is available right now. The glasses still fill."); }
void practise() { self->practice = 0; hear({kPractice, {Cue::Pour, vessel(0), 0, .97, 9, 0}}); words(); }

void hush(int id) { auto i = self->stands.find(id); if (i == self->stands.end()) return; const bool quiet = !self->score.hushed(id); self->score.hush(id, quiet); if (quiet && self->playing == id) self->sound->hush(); const string t = shorten(title(i->second.job), 24); self->undo.push_back({(quiet ? "You will hear " : "Hushed ") + t + " again.", [id, quiet] { self->score.hush(id, !quiet); }}); if (!quiet) self->undo.back().what = t + " is hushed again."; say(quiet ? t + " is hushed. Ctrl+Z to undo." : "You will hear " + t + " again."); words(); }

void neighbour() { const auto ids = onShelf(); if (std::find(ids.begin(), ids.end(), self->chosen) == ids.end()) self->chosen = ids.empty() ? 0 : ids.front(); if (!ids.empty() && self->stands[self->chosen].button) gtk_widget_grab_focus(self->stands[self->chosen].button); }
void putAway(int id) {
    auto i = self->stands.find(id); if (i == self->stands.end() || i->second.put || !i->second.button) return; i->second.put = true; const bool was = self->score.hushed(id); self->score.hush(id, true); if (self->playing == id) self->sound->hush(); const string t = shorten(title(i->second.job), 24);
    self->undo.push_back({t + " is back.", [id, was] { auto k = self->stands.find(id); if (k == self->stands.end()) return; k->second.put = false; self->score.hush(id, was); self->chosen = id; }}); say(t + (i->second.job.state < State::Full ? " is off the shelf. The job itself carries on. Ctrl+Z to undo." : " is off the shelf. Ctrl+Z to undo.")); neighbour(); words(); gtk_widget_queue_allocate(self->shelf);
}
void undo() { if (self->undo.empty()) { say("Nothing to undo."); return; } auto u = std::move(self->undo.back()); self->undo.pop_back(); u.back(); say(u.what); words(); gtk_widget_queue_allocate(self->shelf); neighbour(); }

// ---- jobs coming and going ----

Stand &stand(const Job &j) {
    auto [i, fresh] = self->stands.try_emplace(j.id); Stand &s = i->second; if (!fresh) return s;
    s.box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1); gtk_widget_set_valign(s.box, GTK_ALIGN_START); auto label = [&](const char *k) { GtkWidget *l = gtk_label_new(""); gtk_widget_add_css_class(l, k); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_MIDDLE); gtk_label_set_justify(GTK_LABEL(l), GTK_JUSTIFY_CENTER); gtk_box_append(GTK_BOX(s.box), l); return l; };
    s.name = label("ullage-name"), s.how = label("ullage-how"), s.from = label("ullage-from"); gtk_label_set_ellipsize(GTK_LABEL(s.how), PANGO_ELLIPSIZE_NONE); gtk_label_set_wrap(GTK_LABEL(s.how), TRUE);
    s.button = gtk_button_new(); gtk_button_set_child(GTK_BUTTON(s.button), s.box); gtk_widget_add_css_class(s.button, "ullage-glass"); gtk_widget_set_tooltip_text(s.button, "Hear it now");
    g_signal_connect(s.button, "clicked", G_CALLBACK((+[](GtkButton *, gpointer p) { hearNow(GPOINTER_TO_INT(p)); })), GINT_TO_POINTER(j.id));
    GtkEventController *f = gtk_event_controller_focus_new(); g_signal_connect(f, "enter", G_CALLBACK((+[](GtkEventControllerFocus *, gpointer p) { choose(GPOINTER_TO_INT(p)); })), GINT_TO_POINTER(j.id)); gtk_widget_add_controller(s.button, f);
    gtk_widget_set_parent(s.button, self->shelf); self->order.push_back(j.id); if (!self->chosen) self->chosen = j.id; return s;
}
void drop(int id) { auto i = self->stands.find(id); if (i == self->stands.end()) return; if (i->second.button) gtk_widget_unparent(i->second.button); g_clear_object(&i->second.texture); self->stands.erase(i); std::erase(self->order, id); self->score.forget(id); if (self->chosen == id) self->chosen = 0; }

void arrived(const vector<Job> &jobs) {
    if (!self->shelf || !self->agreed) return; const double now = clockNow(); const size_t before = onShelf().size();
    for (const Job &j : jobs) {
        // The system gives numbers out again: a new job under an old number is a new glass.
        if (auto old = self->stands.find(j.id); old != self->stands.end() && old->second.ended && j.state < State::Full) drop(j.id);
        if (j.aside) { drop(j.id); continue; }
        const bool fresh = !self->stands.count(j.id); Stand &s = stand(j); s.job = j; if (fresh && j.level) s.shown = s.aim = *j.level; if (j.state >= State::Full && !s.ended) s.ended = now; if (fresh) self->practice = -1;
    }
    // Finished glasses make room for working ones, oldest first.
    for (;;) { size_t seen = 0; int oldest = 0; double when = 1e18; for (int id : self->order) { const Stand &s = self->stands[id]; if (s.put) continue; ++seen; if (s.ended && now - s.ended > 10 && s.ended < when) when = s.ended, oldest = id; } if (seen <= size_t(kShelf) || !oldest) break; drop(oldest); }
    for (auto k = self->order.begin(); k != self->order.end();) { const Stand &s = self->stands[*k]; const int id = *k; ++k; if (s.put && s.ended && now - s.ended > 600) { drop(id); k = self->order.begin(); } }
    if (onShelf().size() != before) { const auto ids = onShelf(); if (std::find(ids.begin(), ids.end(), self->chosen) == ids.end()) self->chosen = ids.empty() ? 0 : ids.front(); gtk_widget_queue_allocate(self->shelf); if (GtkWidget *f = gtk_window_get_focus(self->window); !f && self->chosen) neighbour(); }
    words();
}
void watchLoop() {
    Watching how; if (const char *r = g_getenv("ULLAGE_ROOT")) how.root = std::max(1, atoi(r)); Watcher w(how);
    for (;;) { { std::unique_lock l(self->wm); self->wcv.wait_for(l, std::chrono::milliseconds(300), [] { return self->wquit; }); if (self->wquit) return; if (!self->watching) { self->wcv.wait(l, [] { return self->wquit || self->watching; }); if (self->wquit) return; w = Watcher(how); } }
        auto *jobs = new vector<Job>(w.look(clockNow())); g_idle_add_once([](gpointer p) { auto *j = static_cast<vector<Job> *>(p); arrived(*j); delete j; }, jobs); }
}

gboolean ticking(gpointer) {
    const double now = clockNow(); const bool busy = self->sound->busy(); static double last = now, wrote = 0; const double dt = std::min(.2, now - last); last = now;
    if (!busy && self->playing == kPractice) { if (self->phrase.cue == Cue::Pour) { hear({kPractice, {Cue::Brim, vessel(0), .97, 1, .7, 0}}); return G_SOURCE_CONTINUE; } self->practice = -1; self->playing = 0; words(); } else if (!busy) self->playing = 0;
    if (self->agreed && self->practice < 0) { vector<Job> jobs; for (int id : self->order) { const Stand &s = self->stands[id]; if (!s.put) jobs.push_back(s.job); } if (auto h = self->score.next(now, jobs, busy)) hear(*h); }
    if (now - wrote > 5) wrote = now, words();
    for (auto &[id, s] : self->stands) {
        const bool on = self->playing == id && busy && (self->phrase.cue == Cue::Pour || self->phrase.cue == Cue::Brim); const double t = self->sound->at(); const double want = on && t < self->phrase.seconds ? .75 : 0; s.flow = self->still ? want : s.flow + (want - s.flow) * std::min(1., dt * 9); if (s.flow < .01) s.flow = 0;
        double to = s.job.level.value_or(0); if (id == kPractice) { const double x = std::clamp(t / self->phrase.seconds, 0., 1.); to = self->playing == kPractice ? self->phrase.from + (self->phrase.to - self->phrase.from) * x * x * (3 - 2 * x) : 0; s.shown = self->playing == kPractice ? to : s.shown + (0 - s.shown) * std::min(1., dt * 3); if (s.shown < .003) s.shown = 0; } else { s.aim = s.aim + (to - s.aim) * std::min(1., self->still ? 1. : dt * 4); const double tall = self->shelf ? plan(gtk_widget_get_width(self->shelf), gtk_widget_get_height(self->shelf)).tall : 1; if (s.flow > 0 || (std::fabs(s.aim - s.shown) * tall >= .5 && now - s.moved > .5)) s.shown = s.aim, s.moved = now; }
    }
    refresh(now); return G_SOURCE_CONTINUE;
}

// ---- appearance ----

void applyAppearance() { GtkSettings *s = gtk_settings_get_default(); if (self->appearance == "system") gtk_settings_reset_property(s, "gtk-interface-color-scheme"); else g_object_set(s, "gtk-interface-color-scheme", self->appearance == "dark" ? GTK_INTERFACE_COLOR_SCHEME_DARK : GTK_INTERFACE_COLOR_SCHEME_LIGHT, nullptr); }
void dress() {
    int scheme = 0; gboolean motion = TRUE; g_object_get(gtk_settings_get_default(), "gtk-interface-color-scheme", &scheme, "gtk-enable-animations", &motion, nullptr); self->still = !motion; self->dark = self->appearance == "dark" || (self->appearance == "system" && scheme == GTK_INTERFACE_COLOR_SCHEME_DARK); const Look &l = look();
    char names[96]; snprintf(names, sizeof names, "@define-color wall #%06X; @define-color ink #%06X;", l.wall, l.ink); const string sheet = string(names) + kSheet;
    gtk_css_provider_load_from_string(self->css, sheet.c_str());
}

GtkWidget *paragraph(const char *text, const char *k) { GtkWidget *l = gtk_label_new(text); gtk_label_set_wrap(GTK_LABEL(l), TRUE); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_max_width_chars(GTK_LABEL(l), 46); gtk_widget_add_css_class(l, k); return l; }
GtkWidget *deed(const char *text, bool plain, GCallback f) { GtkWidget *b = gtk_button_new_with_mnemonic(text); gtk_widget_add_css_class(b, "ullage-do"); if (plain) gtk_widget_add_css_class(b, "plain"); gtk_widget_set_halign(b, GTK_ALIGN_START); g_signal_connect(b, "clicked", f, nullptr); return b; }

void begin() { self->agreed = true; saveSettings(); self->practice = -1; self->sound->hush(); { std::lock_guard l(self->wm); self->watching = true; } self->wcv.notify_all(); words(); gtk_widget_queue_allocate(self->shelf); }
void stopWatching() { self->agreed = false; saveSettings(); { std::lock_guard l(self->wm); self->watching = false; } while (!self->order.empty()) drop(self->order.front()); self->undo.clear(); self->sound->hush(); words(); }

GtkWidget *makeWelcome() {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); gtk_widget_set_valign(b, GTK_ALIGN_CENTER); gtk_widget_add_css_class(b, "ullage-words");
    gtk_box_append(GTK_BOX(b), paragraph("Ullage", "ullage-head")); gtk_box_append(GTK_BOX(b), paragraph("Start something long, walk away, and hear how full it is.", "ullage-lead"));
    gtk_box_append(GTK_BOX(b), paragraph("Each long command you run in a terminal becomes a glass being filled. Now and then you hear a few seconds of water. The higher it sounds, the nearer it is to done.", "ullage-body"));
    gtk_box_append(GTK_BOX(b), paragraph("To do this, Ullage looks at your own running programs: their names, which files they have open, and how far through them they are. It never opens those files. It writes none of this down, and nothing leaves this computer.", "ullage-body"));
    GtkWidget *r = gtk_flow_box_new(); gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(r), GTK_SELECTION_NONE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(r), 2); gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(r), 12); gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(r), 10); gtk_widget_set_halign(r, GTK_ALIGN_START); gtk_widget_set_margin_top(r, 2);
    for (GtkWidget *w : {deed("_Start watching", false, G_CALLBACK(+[] { begin(); })), deed("_Hear a practice glass", true, G_CALLBACK(+[] { practise(); }))}) { GtkWidget *c = gtk_flow_box_child_new(); gtk_widget_set_focusable(c, FALSE); gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(c), w); gtk_flow_box_append(GTK_FLOW_BOX(r), c); }
    gtk_box_append(GTK_BOX(b), r); GtkWidget *s = gtk_scrolled_window_new(); gtk_widget_add_css_class(s, "ullage-scroll"); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC); gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(s), b); return s;
}
GtkWidget *makeIdle() {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4); gtk_widget_set_valign(b, GTK_ALIGN_END); gtk_widget_set_halign(b, GTK_ALIGN_CENTER); gtk_widget_set_margin_bottom(b, 14);
    GtkWidget *a = gtk_label_new("Start a long command in a terminal. A glass appears after eight seconds."); gtk_label_set_wrap(GTK_LABEL(a), TRUE); gtk_label_set_justify(GTK_LABEL(a), GTK_JUSTIFY_CENTER); gtk_widget_add_css_class(a, "ullage-body"); GtkWidget *d = deed("Hear a _practice glass", true, G_CALLBACK(+[] { practise(); })); gtk_widget_set_halign(d, GTK_ALIGN_CENTER); gtk_widget_set_margin_top(d, 6); gtk_box_append(GTK_BOX(b), a), gtk_box_append(GTK_BOX(b), d); return b;
}

GtkWidget *makeMenu() {
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6); auto head = [&](const char *t) { GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_widget_add_css_class(l, "title"); gtk_box_append(GTK_BOX(b), l); };
    head("Play water"); GtkWidget *first = nullptr; const std::pair<const char *, Manner> ways[] = {{"Now and then", Manner::NowAndThen}, {"Only near the end", Manner::NearTheEnd}, {"Never", Manner::Silent}};
    for (auto &w : ways) { GtkWidget *c = gtk_check_button_new_with_label(w.first); if (first) gtk_check_button_set_group(GTK_CHECK_BUTTON(c), GTK_CHECK_BUTTON(first)); else first = c; gtk_check_button_set_active(GTK_CHECK_BUTTON(c), self->manner == w.second); g_signal_connect(c, "toggled", G_CALLBACK((+[](GtkCheckButton *k, gpointer p) { if (!gtk_check_button_get_active(k)) return; self->manner = self->score.manner = Manner(GPOINTER_TO_INT(p)); if (self->manner == Manner::Silent) self->sound->hush(); saveSettings(); })), GINT_TO_POINTER(int(w.second))); gtk_box_append(GTK_BOX(b), c); }
    head("Loudness"); GtkWidget *v = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1, .05); gtk_range_set_value(GTK_RANGE(v), self->volume); gtk_accessible_update_property(GTK_ACCESSIBLE(v), GTK_ACCESSIBLE_PROPERTY_LABEL, "Loudness", -1); g_signal_connect(v, "value-changed", G_CALLBACK((+[](GtkRange *r) { self->volume = gtk_range_get_value(r); self->sound->loudness(self->volume); saveSettings(); })), nullptr); gtk_box_append(GTK_BOX(b), v);
    head("Colours"); first = nullptr; for (const char *w : {"system", "light", "dark"}) { GtkWidget *c = gtk_check_button_new_with_label(!strcmp(w, "system") ? "Same as the system" : !strcmp(w, "light") ? "Light" : "Dark"); if (first) gtk_check_button_set_group(GTK_CHECK_BUTTON(c), GTK_CHECK_BUTTON(first)); else first = c; gtk_check_button_set_active(GTK_CHECK_BUTTON(c), self->appearance == w); g_signal_connect(c, "toggled", G_CALLBACK((+[](GtkCheckButton *k, gpointer p) { if (!gtk_check_button_get_active(k)) return; self->appearance = static_cast<const char *>(p); saveSettings(); applyAppearance(); dress(); })), gpointer(w)); gtk_box_append(GTK_BOX(b), c); }
    head("Keys"); GtkWidget *k = gtk_label_new("Space: hear this glass now\nLeft, Right: another glass\nM: hush it, or hear it again\nDelete: take it off the shelf\nCtrl+Z: undo\nF11: full screen"); gtk_label_set_xalign(GTK_LABEL(k), 0); gtk_box_append(GTK_BOX(b), k);
    GtkWidget *s = deed("Stop _watching", true, G_CALLBACK(+[] { gtk_menu_button_popdown(GTK_MENU_BUTTON(self->menu)); stopWatching(); })); gtk_widget_set_margin_top(s, 8); gtk_box_append(GTK_BOX(b), s); g_object_set_data(G_OBJECT(b), "stop", s);
    GtkWidget *sc = gtk_scrolled_window_new(); gtk_widget_add_css_class(sc, "ullage-scroll"); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC); gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sc), TRUE); gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sc), 560); gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sc), b);
    GtkWidget *p = gtk_popover_new(); gtk_widget_add_css_class(p, "ullage-pop"); gtk_popover_set_child(GTK_POPOVER(p), sc); g_signal_connect(p, "show", G_CALLBACK((+[](GtkWidget *, gpointer box) { gtk_widget_set_visible(GTK_WIDGET(g_object_get_data(G_OBJECT(box), "stop")), self->agreed); })), b);
    GtkWidget *m = gtk_menu_button_new(); gtk_menu_button_set_label(GTK_MENU_BUTTON(m), "Sound and keys"); gtk_menu_button_set_popover(GTK_MENU_BUTTON(m), p); gtk_widget_add_css_class(m, "ullage-menu"); gtk_widget_set_halign(m, GTK_ALIGN_END); gtk_widget_set_valign(m, GTK_ALIGN_START); gtk_widget_set_margin_top(m, 10); gtk_widget_set_margin_end(m, 10); return m;
}

gboolean keyDown(GtkEventControllerKey *, guint key, guint, GdkModifierType state, gpointer) {
    const auto mods = GdkModifierType(state & (GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK)); if (key == GDK_KEY_F11) { if (gtk_window_is_fullscreen(self->window)) gtk_window_unfullscreen(self->window); else gtk_window_fullscreen(self->window); return TRUE; } if (key == GDK_KEY_Escape && gtk_window_is_fullscreen(self->window)) { gtk_window_unfullscreen(self->window); return TRUE; }
    if (mods == GDK_CONTROL_MASK && (key == GDK_KEY_z || key == GDK_KEY_Z)) { undo(); return TRUE; } if (mods == GDK_CONTROL_MASK && (key == GDK_KEY_q || key == GDK_KEY_w)) { gtk_window_close(self->window); return TRUE; } if (mods) return FALSE;
    const auto ids = onShelf(); if (ids.empty() || !self->agreed) return FALSE; const auto at = std::find(ids.begin(), ids.end(), self->chosen); const int i = at == ids.end() ? 0 : int(at - ids.begin()), n = int(ids.size());
    if (key == GDK_KEY_Left || key == GDK_KEY_Right) { const int to = std::clamp(i + (key == GDK_KEY_Right ? 1 : -1), 0, n - 1); choose(ids[size_t(to)]); gtk_widget_grab_focus(self->stands[self->chosen].button); return TRUE; }
    if (key == GDK_KEY_m || key == GDK_KEY_M) { hush(ids[size_t(i)]); return TRUE; } if (key == GDK_KEY_Delete || key == GDK_KEY_BackSpace) { putAway(ids[size_t(i)]); return TRUE; }
    if (key == GDK_KEY_space && !GTK_IS_BUTTON(gtk_window_get_focus(self->window)) && !GTK_IS_TOGGLE_BUTTON(gtk_window_get_focus(self->window))) { hearNow(ids[size_t(i)]); return TRUE; } return FALSE;
}

void build() {
    self->window = GTK_WINDOW(gtk_application_window_new(self->app)); GtkWidget *w = GTK_WIDGET(self->window); gtk_window_set_title(self->window, "Ullage"); gtk_window_set_default_size(self->window, 1000, 680); gtk_widget_add_css_class(w, "ullage"); self->css = gtk_css_provider_new(); gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(self->css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    self->shelf = GTK_WIDGET(g_object_new(shelf_get_type(), nullptr)); gtk_accessible_update_property(GTK_ACCESSIBLE(self->shelf), GTK_ACCESSIBLE_PROPERTY_LABEL, "Glasses", -1); GtkWidget *o = gtk_overlay_new(); gtk_overlay_set_child(GTK_OVERLAY(o), self->shelf); self->stands[kPractice];
    self->notice = gtk_label_new(""); gtk_label_set_wrap(GTK_LABEL(self->notice), TRUE); gtk_widget_add_css_class(self->notice, "ullage-notice"); gtk_widget_set_halign(self->notice, GTK_ALIGN_START); gtk_widget_set_valign(self->notice, GTK_ALIGN_START); gtk_widget_set_visible(self->notice, FALSE); gtk_widget_set_can_target(self->notice, FALSE);
    self->welcome = makeWelcome(); self->idle = makeIdle(); self->menu = makeMenu(); for (GtkWidget *c : {self->welcome, self->idle, self->notice, self->menu}) gtk_overlay_add_overlay(GTK_OVERLAY(o), c);
    g_signal_connect(o, "get-child-position", G_CALLBACK((+[](GtkOverlay *ov, GtkWidget *c, GdkRectangle *r, gpointer) -> gboolean { if (c != self->welcome) return FALSE; const int W = gtk_widget_get_width(GTK_WIDGET(ov)), H = gtk_widget_get_height(GTK_WIDGET(ov)); const int x = roomForWords(W) ? int(W * .44) : 0; *r = {x, 40, std::max(1, W - x), std::max(1, H - 40)}; return TRUE; })), nullptr);
    gtk_window_set_child(self->window, o); GtkEventController *k = gtk_event_controller_key_new(); g_signal_connect(k, "key-pressed", G_CALLBACK(keyDown), nullptr); gtk_widget_add_controller(w, k); GtkSettings *s = gtk_settings_get_default(); for (const char *p : {"notify::gtk-interface-color-scheme", "notify::gtk-enable-animations"}) g_signal_connect(s, p, G_CALLBACK((+[] { dress(); })), nullptr);
    applyAppearance(); dress(); self->score.manner = self->manner; self->sound->loudness(self->volume); words(); self->painter = std::thread(paintLoop); self->watching = self->agreed; self->watcher = std::thread(watchLoop); self->tick = g_timeout_add(50, ticking, nullptr); gtk_window_present(self->window); if (self->agreed) g_idle_add_once([](gpointer) { gtk_window_set_focus(self->window, nullptr); neighbour(); }, nullptr);
}

void loadFonts() { std::error_code ec; string dir = (std::filesystem::read_symlink("/proc/self/exe", ec).parent_path() / "../share/ullage/fonts").string();
    for (const char *other : {ULLAGE_DATADIR "/fonts", ULLAGE_SOURCE_DATA "/fonts"}) if (!std::filesystem::exists(dir, ec)) dir = other;
    for (const auto &f : std::filesystem::directory_iterator(dir, ec)) if (f.path().extension() == ".ttf") pango_font_map_add_font_file(pango_cairo_font_map_get_default(), f.path().c_str(), nullptr); }

}

int main(int argc, char **argv) {
    g_set_prgname("io.github.ullage.Ullage"); g_set_application_name("Ullage"); App app; self = &app; app.sound = std::make_unique<Sound>(); loadSettings(); loadFonts();
    app.app = gtk_application_new("io.github.ullage.Ullage", getenv("ULLAGE_ROOT") ? G_APPLICATION_NON_UNIQUE : G_APPLICATION_DEFAULT_FLAGS); g_signal_connect(app.app, "activate", G_CALLBACK((+[] { if (!self->window) build(); else gtk_window_present(self->window); })), nullptr);
    g_signal_connect(app.app, "shutdown", G_CALLBACK((+[] { g_clear_handle_id(&self->tick, g_source_remove); g_clear_handle_id(&self->noticeLater, g_source_remove); { std::lock_guard l(self->m); self->quit = true; } self->cv.notify_all(); { std::lock_guard l(self->wm); self->wquit = true; } self->wcv.notify_all(); if (self->painter.joinable()) self->painter.join(); if (self->watcher.joinable()) self->watcher.join(); self->shelf = nullptr; })), nullptr);
    const int status = g_application_run(G_APPLICATION(app.app), argc, argv); app.sound.reset(); for (auto &s : app.stands) g_clear_object(&s.second.texture); g_clear_object(&app.scenery); g_clear_object(&app.nextScenery); g_clear_object(&app.css); g_object_unref(app.app); return status;
}
