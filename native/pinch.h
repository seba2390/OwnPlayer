#ifndef OWNPLAYER_PINCH_H
#define OWNPLAYER_PINCH_H

// How much the trackpad was pinched since the last call: 1 for not at all, more for apart. `at` gets two
// numbers, where the pointer was, in points from the window's top left corner.
float op_pinch_take(float *at);

#endif
