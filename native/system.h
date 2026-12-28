#ifndef OWNPLAYER_SYSTEM_H
#define OWNPLAYER_SYSTEM_H

#include <stdint.h>

// 1 when the Mac is in dark mode, 0 when it isn't. Always 0 elsewhere.
int32_t op_system_dark(void);

// Writes the first language the Mac is set to, such as "da-DK", into `into`, which holds `room` bytes.
// Returns how many it wrote, 0 elsewhere.
uint64_t op_system_language(uint8_t *into, uint64_t room);

#endif
