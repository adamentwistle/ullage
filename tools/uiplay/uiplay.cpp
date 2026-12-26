// Test driver: plays physical keys and a pointer into a headless wlroots session.
// Reads commands: down CODE | up CODE | tap CODE | sleep MS | size W H | move X Y | click | press | lift |
// scroll STEPS | sh COMMAND.  Codes are evdev.  uiplay [layout]
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>
extern "C" {
#include "uiplay-client.h"
}
static wl_seat *seat;
static zwlr_virtual_pointer_manager_v1 *pm;
static zwp_virtual_keyboard_manager_v1 *km;
static uint32_t now() {
    using namespace std::chrono;
    return uint32_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
int main(int argc, char **argv) {
    wl_display *d = wl_display_connect(nullptr);
    if (!d) return std::cerr << "no display\n", 2;
    // Refuse a real desktop: only a session started for tests sets this.
    if (!std::getenv("ULLAGE_TEST_SESSION")) return std::cerr << "not a test session\n", 3;
    static const wl_registry_listener listener{
        [](void *, wl_registry *r, uint32_t n, const char *i, uint32_t) {
            if (!std::strcmp(i, "wl_seat")) seat = static_cast<wl_seat *>(wl_registry_bind(r, n, &wl_seat_interface, 1));
            if (!std::strcmp(i, "zwlr_virtual_pointer_manager_v1")) pm = static_cast<zwlr_virtual_pointer_manager_v1 *>(wl_registry_bind(r, n, &zwlr_virtual_pointer_manager_v1_interface, 1));
            if (!std::strcmp(i, "zwp_virtual_keyboard_manager_v1")) km = static_cast<zwp_virtual_keyboard_manager_v1 *>(wl_registry_bind(r, n, &zwp_virtual_keyboard_manager_v1_interface, 1));
        },
        [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(wl_display_get_registry(d), &listener, nullptr);
    wl_display_roundtrip(d);
    if (!seat || !pm || !km) return std::cerr << "missing protocols\n", 4;
    auto *ptr = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(pm, seat);
    auto *kb = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(km, seat);
    xkb_rule_names names{};
    names.layout = argc > 1 ? argv[1] : "us";
    xkb_keymap *map = xkb_keymap_new_from_names(xkb_context_new(XKB_CONTEXT_NO_FLAGS), &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!map) return std::cerr << "bad layout\n", 5;
    const std::string text = xkb_keymap_get_as_string(map, XKB_KEYMAP_FORMAT_TEXT_V1);
    const int fd = memfd_create("keymap", 0);
    if (write(fd, text.c_str(), text.size() + 1) < 0) return 6;
    zwp_virtual_keyboard_v1_keymap(kb, 1, fd, uint32_t(text.size() + 1));
    xkb_state *state = xkb_state_new(map);
    auto pause = [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };
    wl_display_roundtrip(d);
    pause(500);
    auto key = [&](uint32_t code, bool on) {
        zwp_virtual_keyboard_v1_key(kb, now(), code, on);
        xkb_state_update_key(state, code + 8, on ? XKB_KEY_DOWN : XKB_KEY_UP);
        zwp_virtual_keyboard_v1_modifiers(kb, xkb_state_serialize_mods(state, XKB_STATE_MODS_DEPRESSED), 0, 0, 0);
    };
    auto button = [&](bool on) { zwlr_virtual_pointer_v1_button(ptr, now(), 0x110, on), zwlr_virtual_pointer_v1_frame(ptr); };
    uint32_t w = 1280, h = 720;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream in(line);
        std::string cmd;
        double a = 0, b = 0;
        in >> cmd;
        if (cmd == "sh") {
            std::string rest;
            std::getline(in, rest);
            if (std::system(rest.c_str())) std::cerr << "failed:" << rest << "\n";
            continue;
        }
        in >> a >> b;
        if (cmd == "down") key(uint32_t(a), true);
        else if (cmd == "up") key(uint32_t(a), false);
        else if (cmd == "tap") key(uint32_t(a), true), wl_display_roundtrip(d), pause(40), key(uint32_t(a), false);
        else if (cmd == "sleep") pause(int(a));
        else if (cmd == "size") w = uint32_t(a), h = uint32_t(b);
        else if (cmd == "move") zwlr_virtual_pointer_v1_motion_absolute(ptr, now(), uint32_t(a), uint32_t(b), w, h), zwlr_virtual_pointer_v1_frame(ptr);
        else if (cmd == "press") button(true);
        else if (cmd == "lift") button(false);
        else if (cmd == "click") button(true), wl_display_roundtrip(d), pause(50), button(false);
        else if (cmd == "scroll") zwlr_virtual_pointer_v1_axis(ptr, now(), 0, wl_fixed_from_double(a * 15)), zwlr_virtual_pointer_v1_frame(ptr);
        else if (!cmd.empty() && cmd[0] != '#') std::cerr << "unknown: " << line << "\n";
        wl_display_roundtrip(d);
    }
    pause(100);
}
