#ifdef __linux__
#define _GNU_SOURCE // C17 alone leaves the locks out.
#endif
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
#include <pthread.h>
#endif
#if defined(__GLIBC__)
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/malloc.h>
#include <pthread/qos.h>
#endif

enum { NO_LIBRARY = -1, NO_MODEL = -2, FAILED = -3, TOO_SMALL = -4 };

static const OrtApi *ort;
static OrtEnv *env;
static OrtSession *session;
static OrtMemoryInfo *memory;
// Each thread has its own, since several listen at once.
static _Thread_local char why[512];

// `door` guards what both models share while one is being opened. Those who run the second model hold `room`
// together, and whoever opens or closes it holds it alone.
#ifdef _WIN32
static SRWLOCK door = SRWLOCK_INIT, room = SRWLOCK_INIT;
static void lock_door(void) { AcquireSRWLockExclusive(&door); }
static void unlock_door(void) { ReleaseSRWLockExclusive(&door); }
static void enter(void) { AcquireSRWLockShared(&room); }
static void leave(void) { ReleaseSRWLockShared(&room); }
static void take(void) { AcquireSRWLockExclusive(&room); }
static void give(void) { ReleaseSRWLockExclusive(&room); }
#else
static pthread_mutex_t door = PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t room = PTHREAD_RWLOCK_INITIALIZER;
static void lock_door(void) { pthread_mutex_lock(&door); }
static void unlock_door(void) { pthread_mutex_unlock(&door); }
static void enter(void) { pthread_rwlock_rdlock(&room); }
static void leave(void) { pthread_rwlock_unlock(&room); }
static void take(void) { pthread_rwlock_wrlock(&room); }
static void give(void) { pthread_rwlock_unlock(&room); }
#endif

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

#if defined(__APPLE__)
// Going through a library takes hours. On a Mac's efficiency cores that takes a quarter of the energy, and the
// computer stays cool. The threads of the model that times lyrics therefore belong there, and are lifted to the fast
// cores for as long as somebody waits for them.
enum { CREW = 16, STACK = 8 << 20 };
typedef struct {
    pthread_t thread;
    int busy;
    pthread_override_t lift;
} Hand;
typedef struct {
    OrtThreadWorkerFn work;
    void *with;
} Task;
static pthread_mutex_t crew_door = PTHREAD_MUTEX_INITIALIZER;
// The last place is for the thread that calls the model, which works along.
static Hand crew[CREW + 1];
static int hurried;

// Both with `crew_door` held.
static void lift(Hand *h) { if (h->busy && !h->lift) h->lift = pthread_override_qos_class_start_np(h->thread, QOS_CLASS_USER_INITIATED, 0); }
static void lower(Hand *h) {
    if (h->lift) pthread_override_qos_class_end_np(h->lift);
    h->lift = NULL;
}

static void join_crew(Hand *h, pthread_t thread) {
    h->thread = thread;
    h->busy = 1;
    if (hurried) lift(h);
}

static void leave_crew(Hand *h) {
    lower(h);
    h->busy = 0;
}

static void *work_calmly(void *arg) {
    const Task task = *(Task *)arg;
    free(arg);
    pthread_set_qos_class_self_np(QOS_CLASS_BACKGROUND, 0);
    task.work(task.with);
    return NULL;
}

static OrtCustomThreadHandle start_thread(void *unused, OrtThreadWorkerFn work, void *with) {
    (void)unused;
    Task *task = malloc(sizeof *task);
    if (!task) return NULL;
    *task = (Task){work, with};
    pthread_attr_t attr;
    pthread_t thread;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, STACK);
    const int failed = pthread_create(&thread, &attr, work_calmly, task);
    pthread_attr_destroy(&attr);
    if (failed) { free(task); return NULL; }
    pthread_mutex_lock(&crew_door);
    for (int i = 0; i < CREW; i++) if (!crew[i].busy) { join_crew(&crew[i], thread); break; }
    pthread_mutex_unlock(&crew_door);
    return (OrtCustomThreadHandle)thread;
}

static void end_thread(OrtCustomThreadHandle handle) {
    pthread_t thread = (pthread_t)handle;
    pthread_mutex_lock(&crew_door);
    for (int i = 0; i < CREW; i++) if (crew[i].busy && pthread_equal(crew[i].thread, thread)) leave_crew(&crew[i]);
    pthread_mutex_unlock(&crew_door);
    pthread_join(thread, NULL);
}

// The calling thread is lent to the model, and gets its own standing back.
static qos_class_t lend_self(void) {
    qos_class_t was = QOS_CLASS_UNSPECIFIED;
    pthread_get_qos_class_np(pthread_self(), &was, NULL);
    pthread_set_qos_class_self_np(QOS_CLASS_BACKGROUND, 0);
    pthread_mutex_lock(&crew_door);
    join_crew(&crew[CREW], pthread_self());
    pthread_mutex_unlock(&crew_door);
    return was;
}

static void take_self_back(qos_class_t was) {
    pthread_mutex_lock(&crew_door);
    leave_crew(&crew[CREW]);
    pthread_mutex_unlock(&crew_door);
    pthread_set_qos_class_self_np(was == QOS_CLASS_UNSPECIFIED ? QOS_CLASS_DEFAULT : was, 0);
}

void op_listen_hurry(uint32_t on) {
    pthread_mutex_lock(&crew_door);
    hurried = on != 0;
    for (int i = 0; i <= CREW; i++) if (hurried) lift(&crew[i]); else lower(&crew[i]);
    pthread_mutex_unlock(&crew_door);
}
#else
void op_listen_hurry(uint32_t on) { (void)on; }
#endif

// Opens a model into `into`. `calm` has it stay out of the way until it is hurried. Returns 0 or a negative code.
static int32_t open_model(const char *library, size_t library_len, const char *model, size_t model_len, uint32_t threads, int calm, OrtSession **into) {
    lock_door();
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
#if defined(__APPLE__)
    if (calm && (bad(ort->SessionOptionsSetCustomCreateThreadFn(options, start_thread)) || bad(ort->SessionOptionsSetCustomJoinThreadFn(options, end_thread)))) goto done;
#else
    (void)calm;
#endif
    // Threads that wait for work would otherwise spin, and keep a laptop warm.
    if (bad(ort->AddSessionConfigEntry(options, "session.intra_op.allow_spinning", "0"))) goto done;
#ifdef _WIN32
    wchar_t *path = wide(file);
    int failed = !path || bad(ort->CreateSession(env, path, options, into));
    free(path);
#else
    int failed = bad(ort->CreateSession(env, file, options, into));
#endif
    if (!failed) code = 0;
    // Reading the model takes as much again as keeping it.
    give_back();
done:
    if (options) ort->ReleaseSessionOptions(options);
    free(lib);
    free(file);
    unlock_door();
    return code;
}

int32_t op_listen_open(const char *library, size_t library_len, const char *model, size_t model_len, uint32_t threads) {
    op_listen_close();
    return open_model(library, library_len, model, model_len, threads, 1, &session);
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
#if defined(__APPLE__)
    const qos_class_t was = lend_self();
#endif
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
#if defined(__APPLE__)
    take_self_back(was);
#endif
    give_back();
    return code;
}

uint32_t op_listen_is_open(void) { return session != NULL; }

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

static OrtSession *embedder;

int32_t op_embed_open(const char *library, size_t library_len, const char *model, size_t model_len) {
    enter();
    int open = embedder != NULL;
    leave();
    if (open) return 0;
    take();
    // Another thread may have been first. One thread for each song, as several songs are heard at once.
    int32_t code = embedder ? 0 : open_model(library, library_len, model, model_len, 1, 0, &embedder);
    give();
    return code;
}

int64_t op_embed_run(const float *picture, size_t count, uint64_t frames, uint64_t bands, float *out, size_t cap) {
    if (count != frames * bands) { say("the sound's picture has another size"); return FAILED; }
    enter();
    OrtValue *in = NULL, *result = NULL;
    OrtTensorTypeAndShapeInfo *info = NULL;
    int64_t code = FAILED, shape[4] = {1, 1, (int64_t)frames, (int64_t)bands};
    const char *in_names[] = {"input_features"}, *out_names[] = {"audio_embeds"};
    size_t size = 0;
    float *raw = NULL;
    if (!embedder) { say("no model is open"); goto done; }
    if (bad(ort->CreateTensorWithDataAsOrtValue(memory, (void *)picture, count * sizeof(float), shape, 4, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in))) goto done;
    if (bad(ort->Run(embedder, NULL, in_names, (const OrtValue *const *)&in, 1, out_names, 1, &result))) goto done;
    if (bad(ort->GetTensorTypeAndShape(result, &info)) || bad(ort->GetTensorShapeElementCount(info, &size)) || bad(ort->GetTensorMutableData(result, (void **)&raw))) goto done;
    if (size > cap) { say("no room for the answer"); code = TOO_SMALL; goto done; }
    memcpy(out, raw, size * sizeof(float));
    code = (int64_t)size;
done:
    if (info) ort->ReleaseTensorTypeAndShapeInfo(info);
    if (result) ort->ReleaseValue(result);
    if (in) ort->ReleaseValue(in);
    leave();
    return code;
}

void op_embed_close(void) {
    take();
    if (embedder) ort->ReleaseSession(embedder);
    embedder = NULL;
    give();
    give_back();
}

#ifndef __APPLE__
// There is no Neural Engine here. See neural.h.
#include "neural.h"
uint32_t op_neural_open(const char *folder, size_t folder_len, uint32_t wait_ms) { (void)folder; (void)folder_len; (void)wait_ms; return 0; }
uint32_t op_neural_is_open(void) { return 0; }
int64_t op_neural_begin(const float *samples, size_t count, const uint32_t *letters, size_t letter_count) { (void)samples; (void)count; (void)letters; (void)letter_count; return 0; }
int64_t op_neural_next(float *out, size_t cap) { (void)out; (void)cap; return FAILED; }
void op_neural_end(void) {}
size_t op_neural_why(char *out, size_t cap) { (void)out; (void)cap; return 0; }
void op_neural_close(void) {}
void op_neural_forget(void) {}
uint32_t op_neural_rest(void) { return 0; }
#endif
