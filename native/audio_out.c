#include "audio_out.h"

#include <stdatomic.h>

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include "../vendor/miniaudio/miniaudio.h"

// Seconds of audio the ring holds. The window can stall this long without a gap.
#define RING_SECONDS 4

// Names longer than miniaudio keeps are cut the same way everywhere, so they still compare equal.
static char chosen[MA_MAX_DEVICE_NAME_LENGTH + 1];

// Finds devices. Kept apart from the playing context, so looking never disturbs the sound.
static ma_context finder;
static int has_finder;
static ma_device_info *found;
static ma_uint32 found_count;

static ma_context context;
static ma_device device;
static ma_pcm_rb ring;
static int is_open;
static int is_running;
static _Atomic uint32_t stopped;
static _Atomic uint64_t played;
static _Atomic float mix[4] = {1.0f, 0.0f, 0.0f, 1.0f};

// Runs on the device's thread: no locks, no allocation, no Blood code.
static void on_audio(ma_device *dev, void *out, const void *in, ma_uint32 frames) {
    (void)dev;
    (void)in;
    float *dst = out;  // miniaudio has already filled it with silence
    const float ll = atomic_load_explicit(&mix[0], memory_order_relaxed);
    const float rl = atomic_load_explicit(&mix[1], memory_order_relaxed);
    const float lr = atomic_load_explicit(&mix[2], memory_order_relaxed);
    const float rr = atomic_load_explicit(&mix[3], memory_order_relaxed);
    ma_uint32 left = frames;
    while (left > 0) {
        ma_uint32 n = left;
        void *src = NULL;
        if (ma_pcm_rb_acquire_read(&ring, &n, &src) != MA_SUCCESS || n == 0) break;
        const float *s = src;
        for (ma_uint32 i = 0; i < n; i++) {
            const float l = s[2 * i], r = s[2 * i + 1];
            dst[2 * i] = ll * l + rl * r;
            dst[2 * i + 1] = lr * l + rr * r;
        }
        ma_pcm_rb_commit_read(&ring, n);
        dst += 2 * (size_t)n;
        left -= n;
    }
    atomic_fetch_add_explicit(&played, frames - left, memory_order_release);
}

static void on_notice(const ma_device_notification *notice) {
    if (notice->type == ma_device_notification_type_stopped) atomic_store(&stopped, 1);
}

static ma_result open_context(ma_context *c, uint32_t silent) {
    const ma_backend null_backend = ma_backend_null;
    ma_context_config cc = ma_context_config_init();
    return ma_context_init(silent ? &null_backend : NULL, silent ? 1 : 0, &cc, c);
}

uint32_t op_audio_find(uint32_t silent) {
    found_count = 0;
    if (!has_finder && open_context(&finder, silent) != MA_SUCCESS) return 0;
    has_finder = 1;
    if (!silent && finder.backend == ma_backend_null) return 0;
    if (ma_context_get_devices(&finder, &found, &found_count, NULL, NULL) != MA_SUCCESS) found_count = 0;
    return found_count;
}

size_t op_audio_name(uint32_t at, char *out, size_t cap) {
    if (at >= found_count) return 0;
    const size_t len = strlen(found[at].name);
    const size_t n = len < cap ? len : cap;
    memcpy(out, found[at].name, n);
    return n;
}

void op_audio_choose(const char *name, size_t len) {
    if (len >= sizeof chosen) len = sizeof chosen - 1;
    memcpy(chosen, name, len);
    chosen[len] = 0;
}

uint32_t op_audio_lost(void) { return is_open && is_running && atomic_load(&stopped); }

// The chosen device's id in `context`, or NULL for the default one.
static const ma_device_id *chosen_id(ma_device_id *into) {
    ma_device_info *all = NULL;
    ma_uint32 n = 0;
    if (chosen[0] == 0 || ma_context_get_devices(&context, &all, &n, NULL, NULL) != MA_SUCCESS) return NULL;
    for (ma_uint32 i = 0; i < n; i++) {
        if (strcmp(all[i].name, chosen) != 0) continue;
        *into = all[i].id;
        return into;
    }
    return NULL;
}

int32_t op_audio_open(uint32_t rate, uint32_t silent) {
    op_audio_close();
    if (open_context(&context, silent) != MA_SUCCESS) return -1;
    // miniaudio falls back to its null device when no real one works. Say so instead of playing nothing.
    if (!silent && context.backend == ma_backend_null) {
        ma_context_uninit(&context);
        return -2;
    }
    if (ma_pcm_rb_init(ma_format_f32, 2, rate * RING_SECONDS, NULL, NULL, &ring) != MA_SUCCESS) {
        ma_context_uninit(&context);
        return -3;
    }
    ma_device_config dc = ma_device_config_init(ma_device_type_playback);
    ma_device_id id;
    dc.playback.pDeviceID = chosen_id(&id);
    dc.playback.format = ma_format_f32;
    dc.playback.channels = 2;
    dc.sampleRate = rate;
    dc.dataCallback = on_audio;
    dc.notificationCallback = on_notice;
    if (ma_device_init(&context, &dc, &device) != MA_SUCCESS) {
        ma_pcm_rb_uninit(&ring);
        ma_context_uninit(&context);
        return -4;
    }
    atomic_store(&played, 0);
    is_open = 1;
    is_running = 0;
    return 0;
}

uint64_t op_audio_write(const float *samples, size_t count) {
    if (!is_open) return 0;
    const uint64_t frames = count / 2;
    uint64_t done = 0;
    while (done < frames) {
        const uint64_t want = frames - done;
        ma_uint32 n = want > UINT32_MAX ? UINT32_MAX : (ma_uint32)want;
        void *dst = NULL;
        if (ma_pcm_rb_acquire_write(&ring, &n, &dst) != MA_SUCCESS || n == 0) break;
        memcpy(dst, samples + 2 * done, (size_t)n * 2 * sizeof(float));
        ma_pcm_rb_commit_write(&ring, n);
        done += n;
    }
    return done;
}

uint64_t op_audio_played(void) { return atomic_load_explicit(&played, memory_order_acquire); }

#if defined(MA_APPLE_DESKTOP)
// One number that the system keeps about a device or a stream, or 0.
static UInt32 number_of(AudioObjectID object, AudioObjectPropertySelector what, AudioObjectPropertyScope scope) {
    const AudioObjectPropertyAddress at = {what, scope, 0};
    UInt32 value = 0, size = sizeof value;
    const OSStatus s = ((ma_AudioObjectGetPropertyData_proc)context.coreaudio.AudioObjectGetPropertyData)(object, &at, 0, NULL, &size, &value);
    return s == noErr ? value : 0;
}

static double delay_now(void) {
    const AudioObjectID id = device.coreaudio.deviceObjectIDPlayback;
    const double rate = device.playback.internalSampleRate;
    if (id == 0 || rate <= 0.0) return 0.0;
    const AudioObjectPropertyAddress streams = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, 0};
    AudioObjectID stream[8] = {0};
    UInt32 size = sizeof stream;
    double frames = device.playback.internalPeriodSizeInFrames;
    frames += number_of(id, kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput);
    frames += number_of(id, kAudioDevicePropertySafetyOffset, kAudioObjectPropertyScopeOutput);
    if (((ma_AudioObjectGetPropertyData_proc)context.coreaudio.AudioObjectGetPropertyData)(id, &streams, 0, NULL, &size, stream) == noErr && size >= sizeof stream[0])
        frames += number_of(stream[0], kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal);
    return frames * 1000.0 / rate;
}
#else
static double delay_now(void) {
    const double rate = device.playback.internalSampleRate;
    return rate <= 0.0 ? 0.0 : (double)device.playback.internalPeriodSizeInFrames * device.playback.internalPeriods * 1000.0 / rate;
}
#endif

uint32_t op_audio_delay(void) {
    // The device can change while it plays, so this is asked again now and then, not for every picture.
    static uint32_t known, asked;
    if (!is_open || context.backend == ma_backend_null) return 0;
    if (asked++ % 64 == 0) {
        const double ms = delay_now();
        known = ms > 1000.0 ? 1000 : (uint32_t)(ms + 0.5);
    }
    return known;
}

void op_audio_set_mix(float ll, float rl, float lr, float rr) {
    atomic_store_explicit(&mix[0], ll, memory_order_relaxed);
    atomic_store_explicit(&mix[1], rl, memory_order_relaxed);
    atomic_store_explicit(&mix[2], lr, memory_order_relaxed);
    atomic_store_explicit(&mix[3], rr, memory_order_relaxed);
}

int32_t op_audio_set_running(uint32_t running) {
    if (!is_open) return -1;
    if ((running != 0) == is_running) return 0;
    const ma_result r = running ? ma_device_start(&device) : ma_device_stop(&device);
    if (r != MA_SUCCESS) return -2;
    // The stop that was asked for is no loss.
    atomic_store(&stopped, 0);
    is_running = running != 0;
    return 0;
}

int32_t op_audio_flush(void) {
    if (!is_open) return -1;
    // Stopping waits for the callback, so the ring has no reader while it is reset.
    const int was_running = is_running;
    if (op_audio_set_running(0) != 0) return -2;
    ma_pcm_rb_reset(&ring);
    atomic_store(&played, 0);
    return was_running ? op_audio_set_running(1) : 0;
}

void op_audio_close(void) {
    if (!is_open) return;
    ma_device_uninit(&device);
    ma_pcm_rb_uninit(&ring);
    ma_context_uninit(&context);
    is_open = 0;
    is_running = 0;
}
