// The whole native surface of the lyrics timing. Blood sees only these functions, through
// `ownplayer.listener.NativeOrt` in adapters/onnx_runtime.blood. ONNX Runtime is a library the listener
// downloads together with the model, so it is looked up at run time and nothing links to it.
#ifndef OWNPLAYER_LISTENER_H
#define OWNPLAYER_LISTENER_H

#include <stddef.h>
#include <stdint.h>

// Loads ONNX Runtime from `library` and the model from `model`, both paths in UTF-8. Returns 0 or a
// negative code, and `op_listen_why` then says more. One model is open at a time.
int32_t op_listen_open(const char *library, size_t library_len, const char *model, size_t model_len, uint32_t threads);
// Hears mono sound at 16 kHz. For every step of time it writes the strength of each letter in `letters`, by
// its number in the model, and then that of the strongest letter there is. Strengths are natural logarithms
// of a share of 1. Returns the number of steps, or a negative code.
int64_t op_listen_hear(const float *samples, size_t count, const uint32_t *letters, size_t letter_count, float *out, size_t cap);
// Copies in what went wrong last, as UTF-8 without a closing zero. Returns its length.
size_t op_listen_why(char *out, size_t cap);
void op_listen_close(void);

#endif
