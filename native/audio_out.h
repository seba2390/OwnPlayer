// The whole native surface of OwnPlayer's sound output. Blood sees only these functions, through
// `ownplayer.output.Native` in adapters/miniaudio.blood. There is one output device per process.
#ifndef OWNPLAYER_AUDIO_OUT_H
#define OWNPLAYER_AUDIO_OUT_H

#include <stddef.h>
#include <stdint.h>

// Looks for output devices and returns how many there are. `silent` as in `op_audio_open`.
uint32_t op_audio_find(uint32_t silent);
// Copies the name of the found device `at` into `out`, as UTF-8 without a closing zero. Returns its length.
size_t op_audio_name(uint32_t at, char *out, size_t cap);
// What the found device `at` is: one of the first five, which say how it is connected, or 0 when that isn't known,
// with any of the rest.
enum { OP_BUILT_IN = 1, OP_USB, OP_BLUETOOTH, OP_SCREEN, OP_AIRPLAY, OP_HEADPHONES = 16, OP_LOUDSPEAKER = 32, OP_DEFAULT = 64 };
uint32_t op_audio_traits(uint32_t at);
// The device to open from now on, by name. No name, or one that is gone, means the system's default.
void op_audio_choose(const char *name, size_t len);
// Whether the open device stopped by itself, for example because it was unplugged.
uint32_t op_audio_lost(void);
// Whether the system has taken the sound to another device by itself. It stays silent there until `op_audio_settle`.
uint32_t op_audio_moved(void);
void op_audio_settle(void);
// The name of the device that is open, copied as `op_audio_name` does, or nothing where the system doesn't tell.
size_t op_audio_current(char *out, size_t cap);

// Opens the chosen device for interleaved stereo float at `rate`, stopped. With `silent` nonzero it
// opens miniaudio's null device, which keeps time but makes no sound. Returns 0 or a negative code.
int32_t op_audio_open(uint32_t rate, uint32_t silent);
// Copies in as many whole frames as fit and returns that count. Never blocks.
uint64_t op_audio_write(const float *samples, size_t count);
// Frames the device has taken since the last open or flush.
uint64_t op_audio_played(void);
// Milliseconds from the device taking a frame until it can be heard, as the system tells. Long with wireless headphones.
uint32_t op_audio_delay(void);
// Output left = ll*L + rl*R, output right = lr*L + rr*R.
void op_audio_set_mix(float ll, float rl, float lr, float rr);
int32_t op_audio_set_running(uint32_t running);
// Drops queued frames and sets the played count back to zero.
int32_t op_audio_flush(void);
void op_audio_close(void);

#endif
