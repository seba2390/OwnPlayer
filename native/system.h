#ifndef OWNPLAYER_SYSTEM_H
#define OWNPLAYER_SYSTEM_H

#include <stdint.h>

// 1 when the Mac is in dark mode, 0 when it isn't. Always 0 elsewhere.
int32_t op_system_dark(void);

// 1 while no part of the Mac app's windows can be seen: covered, minimized, or with the screen off. Always 0 elsewhere.
// Only the window's own thread may ask.
int32_t op_system_hidden(void);

// Writes the first language the Mac is set to, such as "da-DK", into `into`, which holds `room` bytes.
// Returns how many it wrote, 0 elsewhere.
uint64_t op_system_language(uint8_t *into, uint64_t room);

// Sends what is written to stderr to the end of the file at `path`, which is `n` bytes long, unless stderr is a
// terminal. Returns 1 when it does.
int32_t op_system_stderr(const uint8_t *path, uint64_t n);

// How many seconds the computer's clock is ahead of UTC at `at`, in seconds since 1970.
int64_t op_system_ahead(int64_t at);

#endif
