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
// The system took the sound to another device by itself. Until the program has decided what to do, nothing is played there.
static _Atomic uint32_t moved;
#if defined(MA_APPLE_DESKTOP)
static _Atomic uint32_t home;
#endif
// Frames ever put into the ring and taken out of it. What was put in before `from` is skipped instead of played.
static uint64_t written;
static _Atomic uint64_t taken;
static _Atomic uint64_t from;
static _Atomic float mix[4] = {1.0f, 0.0f, 0.0f, 1.0f};

// Runs on the device's thread: no locks, no allocation, no Blood code.
static void on_audio(ma_device *dev, void *out, const void *in, ma_uint32 frames) {
    (void)in;
#if defined(MA_APPLE_DESKTOP)
    // miniaudio tells of a move only once the new device plays, which is too late for loudspeakers to stay quiet.
    if (dev->pContext->backend == ma_backend_coreaudio && dev->coreaudio.deviceObjectIDPlayback != atomic_load_explicit(&home, memory_order_relaxed)) atomic_store(&moved, 1);
#else
    (void)dev;
#endif
    if (atomic_load(&moved)) return;
    float *dst = out;  // miniaudio has already filled it with silence
    const float ll = atomic_load_explicit(&mix[0], memory_order_relaxed);
    const float rl = atomic_load_explicit(&mix[1], memory_order_relaxed);
    const float lr = atomic_load_explicit(&mix[2], memory_order_relaxed);
    const float rr = atomic_load_explicit(&mix[3], memory_order_relaxed);
    uint64_t at = atomic_load_explicit(&taken, memory_order_relaxed);
    const uint64_t start = atomic_load_explicit(&from, memory_order_acquire);
    while (at < start) {
        const uint64_t gone = start - at;
        ma_uint32 n = gone > UINT32_MAX ? UINT32_MAX : (ma_uint32)gone;
        void *src = NULL;
        if (ma_pcm_rb_acquire_read(&ring, &n, &src) != MA_SUCCESS || n == 0) break;
        ma_pcm_rb_commit_read(&ring, n);
        at += n;
    }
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
    atomic_store_explicit(&taken, at + (frames - left), memory_order_release);
}

static void on_notice(const ma_device_notification *notice) {
    if (notice->type == ma_device_notification_type_stopped) atomic_store(&stopped, 1);
#if !defined(MA_APPLE_DESKTOP)
    if (notice->type == ma_device_notification_type_rerouted) atomic_store(&moved, 1);
#endif
}

static ma_result open_context(ma_context *c, uint32_t silent) {
    const ma_backend null_backend = ma_backend_null;
    ma_context_config cc = ma_context_config_init();
    return ma_context_init(silent ? &null_backend : NULL, silent ? 1 : 0, &cc, c);
}

#if defined(MA_APPLE_DESKTOP)
// One number that the system keeps about a device or a stream, or 0.
static UInt32 number_of(ma_context *c, AudioObjectID object, AudioObjectPropertySelector what, AudioObjectPropertyScope scope) {
    const AudioObjectPropertyAddress at = {what, scope, 0};
    UInt32 value = 0, size = sizeof value;
    const OSStatus s = ((ma_AudioObjectGetPropertyData_proc)c->coreaudio.AudioObjectGetPropertyData)(object, &at, 0, NULL, &size, &value);
    return s == noErr ? value : 0;
}

// The first way out of a device, or 0.
static AudioObjectID stream_of(ma_context *c, AudioObjectID id) {
    const AudioObjectPropertyAddress streams = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, 0};
    AudioObjectID stream[8] = {0};
    UInt32 size = sizeof stream;
    const OSStatus s = ((ma_AudioObjectGetPropertyData_proc)c->coreaudio.AudioObjectGetPropertyData)(id, &streams, 0, NULL, &size, stream);
    return s == noErr && size >= sizeof stream[0] ? stream[0] : 0;
}

static uint32_t traits_of(const ma_device_info *d) {
    AudioObjectID id = 0;
    if (finder.backend != ma_backend_coreaudio || ma_find_AudioObjectID(&finder, ma_device_type_playback, &d->id, &id) != MA_SUCCESS) return 0;
    uint32_t way = 0;
    switch (number_of(&finder, id, kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal)) {
        case kAudioDeviceTransportTypeBuiltIn: way = OP_BUILT_IN; break;
        case kAudioDeviceTransportTypeUSB: way = OP_USB; break;
        case kAudioDeviceTransportTypeBluetooth:
        case kAudioDeviceTransportTypeBluetoothLE: way = OP_BLUETOOTH; break;
        case kAudioDeviceTransportTypeHDMI:
        case kAudioDeviceTransportTypeDisplayPort: way = OP_SCREEN; break;
        case kAudioDeviceTransportTypeAirPlay: way = OP_AIRPLAY; break;
    }
    const AudioObjectID stream = stream_of(&finder, id);
    const UInt32 end = stream ? number_of(&finder, stream, kAudioStreamPropertyTerminalType, kAudioObjectPropertyScopeGlobal) : 0;
    // Older Macs have one device for the speakers and the socket, which says what is plugged in.
    const UInt32 source = way == OP_BUILT_IN ? number_of(&finder, id, kAudioDevicePropertyDataSource, kAudioObjectPropertyScopeOutput) : 0;
    if (end == kAudioStreamTerminalTypeHeadphones || source == 'hdpn') way |= OP_HEADPHONES;
    if (end == kAudioStreamTerminalTypeSpeaker || source == 'ispk') way |= OP_LOUDSPEAKER;
    return way;
}
#elif defined(__linux__)
// PulseAudio and PipeWire name a device after what it hangs on, such as "bluez_output.AA_BB" or "alsa_output.usb-Maker".
static uint32_t traits_of(const ma_device_info *d) {
    if (finder.backend != ma_backend_pulseaudio) return 0;
    const char *id = d->id.pulse;
    if (strncmp(id, "bluez", 5) == 0) return OP_BLUETOOTH;
    if (strstr(id, "hdmi")) return OP_SCREEN;
    if (strstr(id, ".usb-")) return OP_USB;
    if (strstr(id, "raop")) return OP_AIRPLAY;
    return strstr(id, ".pci-") || strstr(id, ".platform-") ? OP_BUILT_IN : 0;
}
#else
static uint32_t traits_of(const ma_device_info *d) { (void)d; return 0; }
#endif

uint32_t op_audio_traits(uint32_t at) { return at >= found_count ? 0 : traits_of(&found[at]) | (found[at].isDefault ? OP_DEFAULT : 0); }

uint32_t op_audio_find(uint32_t silent) {
    found_count = 0;
    if (!has_finder && open_context(&finder, silent) != MA_SUCCESS) return 0;
    has_finder = 1;
    if (!silent && finder.backend == ma_backend_null) return 0;
    if (ma_context_get_devices(&finder, &found, &found_count, NULL, NULL) != MA_SUCCESS) found_count = 0;
#if defined(__linux__)
    // Besides the sound cards ALSA lists its own converters, whose names have no card in them.
    if (finder.backend == ma_backend_alsa) {
        ma_uint32 kept = 0;
        for (ma_uint32 i = 0; i < found_count; i++)
            if (strchr(found[i].id.alsa, ':')) found[kept++] = found[i];
        found_count = kept;
    }
#endif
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

uint32_t op_audio_lost(void) {
    if (!is_open) return 0;
#if defined(MA_APPLE_DESKTOP)
    // A device that was chosen by name just falls silent when it goes away.
    if (context.backend == ma_backend_coreaudio && chosen[0] && !number_of(&context, device.coreaudio.deviceObjectIDPlayback, kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal)) return 1;
#elif defined(__linux__)
    // PulseAudio ends the stream to a device that was chosen by name, and miniaudio doesn't say so.
    if (context.backend == ma_backend_pulseaudio && ((ma_pa_stream_get_state_proc)context.pulse.pa_stream_get_state)((ma_pa_stream *)device.pulse.pStreamPlayback) != MA_PA_STREAM_READY) return 1;
#endif
    return is_running && atomic_load(&stopped);
}

uint32_t op_audio_moved(void) { return is_open && atomic_load(&moved); }

void op_audio_settle(void) {
#if defined(MA_APPLE_DESKTOP)
    if (is_open && context.backend == ma_backend_coreaudio) atomic_store(&home, device.coreaudio.deviceObjectIDPlayback);
#endif
    atomic_store(&moved, 0);
}

size_t op_audio_current(char *out, size_t cap) {
    if (!is_open) return 0;
    char name[MA_MAX_DEVICE_NAME_LENGTH + 1] = {0};
#if defined(MA_APPLE_DESKTOP)
    if (context.backend == ma_backend_coreaudio) ma_get_AudioObject_name(&context, device.coreaudio.deviceObjectIDPlayback, sizeof name, name);
#elif defined(__linux__)
    if (context.backend == ma_backend_pulseaudio) {
        const char *id = ((ma_pa_stream_get_device_name_proc)context.pulse.pa_stream_get_device_name)((ma_pa_stream *)device.pulse.pStreamPlayback);
        for (ma_uint32 i = 0; id && i < found_count; i++)
            if (strcmp(found[i].id.pulse, id) == 0) memcpy(name, found[i].name, sizeof found[i].name);
    }
#endif
    const size_t len = strlen(name), n = len < cap ? len : cap;
    memcpy(out, name, n);
    return n;
}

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
    written = 0;
    atomic_store(&taken, 0);
    atomic_store(&from, 0);
    atomic_store(&stopped, 0);
    is_open = 1;
    is_running = 0;
    op_audio_settle();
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
    written += done;
    return done;
}

uint64_t op_audio_played(void) {
    const uint64_t at = atomic_load_explicit(&taken, memory_order_acquire), start = atomic_load_explicit(&from, memory_order_relaxed);
    return at > start ? at - start : 0;
}

#if defined(MA_APPLE_DESKTOP)
static double delay_now(void) {
    const AudioObjectID id = device.coreaudio.deviceObjectIDPlayback;
    const double rate = device.playback.internalSampleRate;
    if (id == 0 || rate <= 0.0) return 0.0;
    double frames = device.playback.internalPeriodSizeInFrames;
    frames += number_of(&context, id, kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput);
    frames += number_of(&context, id, kAudioDevicePropertySafetyOffset, kAudioObjectPropertyScopeOutput);
    const AudioObjectID stream = stream_of(&context, id);
    if (stream) frames += number_of(&context, stream, kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal);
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
    atomic_store_explicit(&from, written, memory_order_release);
    if (is_running) {
        // Stopping the device and starting it again takes about 50 ms, so the callback skips what is left instead, which
        // it does within a period. Whatever comes next needs the room.
        for (int turn = 0; turn < 60; turn++) {
            if (atomic_load_explicit(&taken, memory_order_acquire) >= written) return 0;
            ma_sleep(1);
        }
    }
    // Nobody reads the ring of a stopped device. One that hangs is stopped first: that waits for the callback.
    const int was_running = is_running;
    if (op_audio_set_running(0) != 0) return -2;
    ma_pcm_rb_reset(&ring);
    atomic_store(&taken, written);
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
