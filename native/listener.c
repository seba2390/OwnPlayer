#include "listener.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../vendor/onnxruntime/onnxruntime_c_api.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#if defined(__GLIBC__)
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/malloc.h>
#endif

enum { NO_LIBRARY = -1, NO_MODEL = -2, FAILED = -3, TOO_SMALL = -4 };

static const OrtApi *ort;
static OrtEnv *env;
static OrtSession *session;
static OrtMemoryInfo *memory;
static char why[512];

static void say(const char *text) {
    strncpy(why, text ? text : "", sizeof why - 1);
    why[sizeof why - 1] = 0;
}

// Keeps what a failed call says. Returns whether it failed.
static int bad(OrtStatus *status) {
    if (!status) return 0;
    say(ort->GetErrorMessage(status));
    ort->ReleaseStatus(status);
    return 1;
}

static char *text_of(const char *s, size_t len) {
    char *out = malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, s, len);
    out[len] = 0;
    return out;
}

#ifdef _WIN32
static wchar_t *wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *out = n > 0 ? malloc((size_t)n * sizeof(wchar_t)) : NULL;
    if (out) MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n);
    return out;
}
#endif

// Freed memory otherwise stays with the program, hundreds of megabytes of it.
static void give_back(void) {
#if defined(__GLIBC__)
    malloc_trim(0);
#elif defined(__APPLE__)
    malloc_zone_pressure_relief(NULL, 0);
#endif
}

// The library stays loaded until the program ends: taking it out again isn't safe while its threads wind down.
static int load(const char *library) {
    if (ort) return 1;
    const OrtApiBase *(*base)(void) = NULL;
#ifdef _WIN32
    wchar_t *path = wide(library);
    HMODULE lib = path ? LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS) : NULL;
    free(path);
    if (!lib) { say("the library could not be loaded"); return 0; }
    FARPROC found = GetProcAddress(lib, "OrtGetApiBase");
#else
    void *lib = dlopen(library, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { say(dlerror()); return 0; }
    void *found = dlsym(lib, "OrtGetApiBase");
#endif
    memcpy(&base, &found, sizeof base);
    if (base) ort = base()->GetApi(ORT_API_VERSION);
    if (!ort) say("the library is of another version");
    return ort != NULL;
}

int32_t op_listen_open(const char *library, size_t library_len, const char *model, size_t model_len, uint32_t threads) {
    op_listen_close();
    char *lib = text_of(library, library_len), *file = text_of(model, model_len);
    OrtSessionOptions *options = NULL;
    int32_t code = NO_LIBRARY;
    if (!lib || !file || !load(lib)) goto done;
    code = NO_MODEL;
    if (!env && bad(ort->CreateEnv(ORT_LOGGING_LEVEL_FATAL, "ownplayer", &env))) goto done;
    if (!memory && bad(ort->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &memory))) goto done;
    if (bad(ort->CreateSessionOptions(&options))) goto done;
    if (bad(ort->SetIntraOpNumThreads(options, (int)threads))) goto done;
    // Otherwise the memory of the largest piece is held until the model is closed.
    if (bad(ort->DisableCpuMemArena(options))) goto done;
    // Threads that wait for work would otherwise spin, and keep a laptop warm.
    if (bad(ort->AddSessionConfigEntry(options, "session.intra_op.allow_spinning", "0"))) goto done;
#ifdef _WIN32
    wchar_t *path = wide(file);
    int failed = !path || bad(ort->CreateSession(env, path, options, &session));
    free(path);
#else
    int failed = bad(ort->CreateSession(env, file, options, &session));
#endif
    if (!failed) code = 0;
    // Reading the model takes as much again as keeping it.
    give_back();
done:
    if (options) ort->ReleaseSessionOptions(options);
    free(lib);
    free(file);
    return code;
}

// Turns one step's raw numbers into logarithms of shares.
static void step(const float *raw, size_t width, const uint32_t *letters, size_t count, float *out) {
    float most = raw[0];
    for (size_t i = 1; i < width; i++) if (raw[i] > most) most = raw[i];
    double sum = 0;
    for (size_t i = 0; i < width; i++) sum += exp((double)(raw[i] - most));
    float all = (float)log(sum);
    for (size_t i = 0; i < count; i++) out[i] = letters[i] < width ? raw[letters[i]] - most - all : -30.0f;
    out[count] = -all;
}

int64_t op_listen_hear(const float *samples, size_t count, const uint32_t *letters, size_t letter_count, float *out, size_t cap) {
    if (!session) { say("no model is open"); return FAILED; }
    OrtValue *in = NULL, *result = NULL;
    OrtTensorTypeAndShapeInfo *info = NULL;
    int64_t code = FAILED, shape[2] = {1, (int64_t)count}, size[3];
    const char *in_names[] = {"x"}, *out_names[] = {"logits"};
    size_t dims = 0;
    float *raw = NULL;
    // ONNX Runtime wants the sound writable but doesn't write to it.
    if (bad(ort->CreateTensorWithDataAsOrtValue(memory, (void *)samples, count * sizeof(float), shape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in))) goto done;
    if (bad(ort->Run(session, NULL, in_names, (const OrtValue *const *)&in, 1, out_names, 1, &result))) goto done;
    if (bad(ort->GetTensorTypeAndShape(result, &info)) || bad(ort->GetDimensionsCount(info, &dims))) goto done;
    if (dims != 3) { say("the model answers in another shape"); goto done; }
    if (bad(ort->GetDimensions(info, size, 3)) || bad(ort->GetTensorMutableData(result, (void **)&raw))) goto done;
    size_t steps = (size_t)size[1], width = (size_t)size[2];
    if (steps * (letter_count + 1) > cap) { say("no room for the answer"); code = TOO_SMALL; goto done; }
    for (size_t t = 0; t < steps; t++) step(raw + t * width, width, letters, letter_count, out + t * (letter_count + 1));
    code = (int64_t)steps;
done:
    if (info) ort->ReleaseTensorTypeAndShapeInfo(info);
    if (result) ort->ReleaseValue(result);
    if (in) ort->ReleaseValue(in);
    give_back();
    return code;
}

size_t op_listen_why(char *out, size_t cap) {
    size_t n = strlen(why);
    if (n > cap) n = cap;
    memcpy(out, why, n);
    return n;
}

void op_listen_close(void) {
    if (session) ort->ReleaseSession(session);
    session = NULL;
    give_back();
}
