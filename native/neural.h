// The model that times lyrics on a Mac's Neural Engine, where it takes a fraction of the time and the energy. Blood sees
// only these functions, through `ownplayer.listener.NativeNeural` in adapters/onnx_runtime.blood. On other computers they
// say that there is nothing (at the end of listener.c). One thread uses them; the work goes on in others.
#ifndef OWNPLAYER_NEURAL_H
#define OWNPLAYER_NEURAL_H

#include <stddef.h>
#include <stdint.h>

// The model is made ready beside the program's work: the first time from the downloaded file in `folder`, which takes
// a minute or two, and after that in a second. Waits up to `wait_ms` when it was made before. Returns 1 once it can be
// used.
uint32_t op_neural_open(const char *folder, size_t folder_len, uint32_t wait_ms);
uint32_t op_neural_is_open(void);
// Takes a whole song, mono at 16 kHz, and starts on it. Returns how many stretches `op_neural_next` will give, 0 when
// the model isn't ready, or a negative code. `letters` is as for `op_listen_hear`.
int64_t op_neural_begin(const float *samples, size_t count, const uint32_t *letters, size_t letter_count);
// Waits for the next stretch, and writes its steps as `op_listen_hear` does. Returns how many, or a negative code.
int64_t op_neural_next(float *out, size_t cap);
// Drops what is left of the song.
void op_neural_end(void);
// Copies in what went wrong last. Returns its length.
size_t op_neural_why(char *out, size_t cap);
// Lets go of the model. What is being made ready is finished for the next time.
void op_neural_close(void);
// The same, but gives that up too. For when the folder is removed.
void op_neural_forget(void);
// Whether long work should wait: 1 while the computer runs on its battery, 2 while it is hot, or 0.
uint32_t op_neural_rest(void);

#endif
