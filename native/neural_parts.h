// Writes the network that times lyrics as Core ML packages, from the ONNX file that is downloaded for ONNX Runtime. Plain
// C, so that it can be checked on any computer.
#ifndef OWNPLAYER_NEURAL_PARTS_H
#define OWNPLAYER_NEURAL_PARTS_H

#include <stddef.h>

// The first turns sound into steps, and each of the others is four of the 24 layers. Larger parts take the Neural
// Engine many minutes to make ready.
enum { NEURAL_PARTS = 7, NEURAL_STEPS = 799, NEURAL_TOKENS = 9812, NEURAL_ROWS = 17, NEURAL_ROW = 15120, NEURAL_ROW_HOP = 15040, NEURAL_SOUND = 256000 };

// Writes part `n` of the model in the file `onnx` as the package `folder`, which must not exist yet. Returns 0, or puts
// what is wrong in `why`.
int neural_write_part(const char *onnx, const char *folder, int n, char *why, size_t cap);

#endif
