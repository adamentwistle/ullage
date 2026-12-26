#include "sound.hpp"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

namespace ullage {
namespace { double clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
double lasts(const Phrase &p) { return p.seconds + (p.cue == Cue::Brim || p.cue == Cue::Ring ? 2.6 : .7); } }

struct Sound::Impl {
    pw_thread_loop *loop{}; pw_stream *stream{}; spa_hook unused{};
    Pourer pourer; Phrase next; std::atomic<bool> waiting{false}, stop{false}, sounding{false}, failed{false}; std::atomic<float> gain{.35f}; float slow = .35f;
    bool up = false, active = false; double began = -1e9, length = 0, tried = -1e9;

    static void process(void *data) {
        auto *me = static_cast<Impl *>(data); pw_buffer *b = pw_stream_dequeue_buffer(me->stream); if (!b) return; spa_data &d = b->buffer->datas[0];
        if (d.data) {
            uint32_t frames = d.maxsize / 8; if (b->requested) frames = std::min(frames, uint32_t(b->requested)); auto *out = static_cast<float *>(d.data); std::memset(out, 0, frames * 8);
            if (me->waiting.load(std::memory_order_acquire)) { me->pourer.begin(me->next); me->waiting.store(false, std::memory_order_release); } if (me->stop.exchange(false)) me->pourer.hush();
            me->slow += (me->gain - me->slow) * .2f; me->pourer.render(out, frames, me->slow); me->sounding = me->pourer.busy(); d.chunk->offset = 0, d.chunk->stride = 8, d.chunk->size = frames * 8;
        }
        pw_stream_queue_buffer(me->stream, b);
    }
    static void changed(void *data, pw_stream_state, pw_stream_state now, const char *) { auto *me = static_cast<Impl *>(data); if (now == PW_STREAM_STATE_ERROR || (now == PW_STREAM_STATE_UNCONNECTED && me->up)) me->failed = true; }
    void start() {
        failed = false; tried = clock(); pw_init(nullptr, nullptr); loop = pw_thread_loop_new("ullage-sound", nullptr); if (!loop) { failed = true; return; }
        static const pw_stream_events events = [] { pw_stream_events e{}; e.version = PW_VERSION_STREAM_EVENTS; e.state_changed = changed; e.process = process; return e; }();
        stream = pw_stream_new_simple(pw_thread_loop_get_loop(loop), "Ullage", pw_properties_new(PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback", PW_KEY_MEDIA_ROLE, "Notification", PW_KEY_APP_NAME, "Ullage", nullptr), &events, this);
        uint8_t space[1024]; spa_pod_builder pod{}; spa_pod_builder_init(&pod, space, sizeof space); spa_audio_info_raw info{}; info.format = SPA_AUDIO_FORMAT_F32, info.rate = 48000, info.channels = 2; info.position[0] = SPA_AUDIO_CHANNEL_FL, info.position[1] = SPA_AUDIO_CHANNEL_FR;
        const spa_pod *params[] = {spa_format_audio_raw_build(&pod, SPA_PARAM_EnumFormat, &info)};
        if (!stream || pw_stream_connect(stream, PW_DIRECTION_OUTPUT, PW_ID_ANY, pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS), params, 1) < 0 || pw_thread_loop_start(loop) < 0) failed = true;
        up = active = true;
    }
    void finish() { up = false; if (loop) pw_thread_loop_stop(loop); if (stream) pw_stream_destroy(stream); if (loop) pw_thread_loop_destroy(loop), pw_deinit(); stream = nullptr, loop = nullptr; sounding = waiting = false; }
    void run(bool on) { if (!stream || failed || active == on) return; pw_thread_loop_lock(loop); pw_stream_set_active(stream, on); pw_thread_loop_unlock(loop); active = on; }
    ~Impl() { finish(); }
};

Sound::Sound() : impl_(std::make_unique<Impl>()) {}
Sound::~Sound() = default;
bool Sound::failed() const { return impl_->failed; }
void Sound::loudness(double v) { impl_->gain = float(v * v); }
double Sound::at() { return clock() - impl_->began; }
void Sound::hush() { Impl &i = *impl_; i.stop = true; i.length = std::min(i.length, clock() - i.began + .25); }
void Sound::play(const Phrase &p) {
    Impl &i = *impl_; if (i.failed && clock() - i.tried > 5) i.finish(), i.failed = false;   // the sound service may have come back
    if (!i.up && !i.failed) i.start();
    if (i.up && !i.waiting.load(std::memory_order_acquire)) i.next = p, i.stop = false, i.waiting.store(true, std::memory_order_release); i.run(true); i.began = clock(), i.length = lasts(p);
}
bool Sound::busy() { Impl &i = *impl_; const bool on = clock() - i.began < i.length || (!i.failed && clock() - i.began < i.length + 1 && (i.sounding || i.waiting)); if (!on) i.run(false); return on; }
}
