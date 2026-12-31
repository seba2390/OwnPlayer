// Core ML has the sound's first layers on the graphics chip, as the Neural Engine takes minutes over them, and the rest
// on the Neural Engine in six parts. Three pieces of a song are under way at a time, each at another stage.
#include "neural.h"
#include "neural_parts.h"

#import <Accelerate/Accelerate.h>
#import <CoreML/CoreML.h>
#import <Foundation/Foundation.h>
#import <IOKit/ps/IOPowerSources.h>
#include <pthread.h>
#include <stdatomic.h>

enum { FAILED = -3, TOO_SMALL = -4, STEP = 320, RATE = 16000, UNDER_WAY = 4 };
// How far apart pieces begin, and how many of the steps they share the later one leaves to the earlier.
enum { HOP = 14 * RATE, CONTEXT = 50 };
// Goes up when the files are written in another way.
static NSString *const VERSION = @"1";
// All of the parts, and what is there twice for a moment.
static const long long ROOM = 1600000000;

static pthread_mutex_t door = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
// All with `door` held.
static NSArray<MLModel *> *models;
static BOOL wanted, preparing, broken;
static char why[512];
// Read while the work goes on.
static atomic_bool given_up;

static void say(NSString *text) {
    pthread_mutex_lock(&door);
    strlcpy(why, text.UTF8String ?: "", sizeof why);
    pthread_mutex_unlock(&door);
}

size_t op_neural_why(char *out, size_t cap) {
    pthread_mutex_lock(&door);
    const size_t n = MIN(strlen(why), cap);
    memcpy(out, why, n);
    pthread_mutex_unlock(&door);
    return n;
}

// Making it ready

static NSString *part_name(int n) { return [NSString stringWithFormat:@"part%d.mlmodelc", n]; }

static NSURL *compiled(NSURL *package, NSError **error) {
    __block NSURL *out = nil;
    __block NSError *wrong = nil;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [MLModel compileModelAtURL:package completionHandler:^(NSURL *made, NSError *e) {
        out = made;
        wrong = e;
        dispatch_semaphore_signal(done);
    }];
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    if (error) *error = wrong;
    return out;
}

static BOOL is_made(NSString *folder) {
    NSString *said = [NSString stringWithContentsOfFile:[folder stringByAppendingPathComponent:@"neural/version"] encoding:NSUTF8StringEncoding error:nil];
    return [said isEqualToString:VERSION];
}

// Writes the parts beside where they go, and moves them there together, so that a half of them is never found.
static BOOL make(NSString *folder, NSString **wrong) {
    NSFileManager *files = NSFileManager.defaultManager;
    NSString *part = [folder stringByAppendingPathComponent:@"neural.part"], *whole = [folder stringByAppendingPathComponent:@"neural"];
    NSNumber *room = nil;
    [[NSURL fileURLWithPath:folder] getResourceValue:&room forKey:NSURLVolumeAvailableCapacityForImportantUsageKey error:nil];
    if (room && room.longLongValue < ROOM) { *wrong = @"there is not enough room on the disk"; return NO; }
    [files removeItemAtPath:part error:nil];
    NSError *e = nil;
    BOOL good = [files createDirectoryAtPath:part withIntermediateDirectories:NO attributes:nil error:&e];
    for (int n = 0; good && n < NEURAL_PARTS; n++) @autoreleasepool {
        if (atomic_load(&given_up)) { good = NO; break; }
        NSString *package = [part stringByAppendingPathComponent:@"next.mlpackage"];
        char said[256];
        if (neural_write_part([folder stringByAppendingPathComponent:@"model.int8.onnx"].fileSystemRepresentation, package.fileSystemRepresentation, n, said, sizeof said)) {
            *wrong = @(said);
            good = NO;
            break;
        }
        NSError *mine = nil;
        NSURL *made = compiled([NSURL fileURLWithPath:package], &mine);
        good = made && [files moveItemAtURL:made toURL:[NSURL fileURLWithPath:[part stringByAppendingPathComponent:part_name(n)]] error:&mine];
        if (made && !good) [files removeItemAtURL:made error:nil];
        [files removeItemAtPath:package error:nil];
        if (!good) *wrong = mine.localizedDescription;
    }
    if (good) good = [VERSION writeToFile:[part stringByAppendingPathComponent:@"version"] atomically:YES encoding:NSUTF8StringEncoding error:&e];
    if (good) {
        [files removeItemAtPath:whole error:nil];
        good = !atomic_load(&given_up) && [files moveItemAtPath:part toPath:whole error:&e];
    }
    if (!good) {
        [files removeItemAtPath:part error:nil];
        if (!*wrong) *wrong = e ? e.localizedDescription : @"it was given up";
    }
    return good;
}

static NSArray<MLModel *> *loaded(NSString *folder, NSString **wrong) {
    NSMutableArray<MLModel *> *all = [NSMutableArray new];
    for (int n = 0; n < NEURAL_PARTS && !atomic_load(&given_up); n++) {
        MLModelConfiguration *how = [MLModelConfiguration new];
        how.computeUnits = n == 0 ? MLComputeUnitsCPUAndGPU : MLComputeUnitsCPUAndNeuralEngine;
        NSError *e = nil;
        NSString *path = [[folder stringByAppendingPathComponent:@"neural"] stringByAppendingPathComponent:part_name(n)];
        MLModel *m = [MLModel modelWithContentsOfURL:[NSURL fileURLWithPath:path] configuration:how error:&e];
        if (!m) { *wrong = e.localizedDescription; return nil; }
        [all addObject:m];
    }
    return all.count == NEURAL_PARTS ? all : nil;
}

static void prepare(NSString *folder) {
    NSString *wrong = nil, *note = [folder stringByAppendingPathComponent:@"neural.failed"], *system = NSProcessInfo.processInfo.operatingSystemVersionString;
    NSArray<MLModel *> *all = nil;
    BOOL made = is_made(folder);
    // What didn't work once won't work until the system is another.
    if (!made && [[NSString stringWithContentsOfFile:note encoding:NSUTF8StringEncoding error:nil] isEqualToString:system]) wrong = @"it didn't work on this system before";
    else if (made || make(folder, &wrong)) all = loaded(folder, &wrong);
    const BOOL full = [wrong containsString:@"room"];
    if (!all && !atomic_load(&given_up)) {
        if (made) [NSFileManager.defaultManager removeItemAtPath:[folder stringByAppendingPathComponent:@"neural"] error:nil];
        else if (!full) [system writeToFile:note atomically:YES encoding:NSUTF8StringEncoding error:nil];
    }
    if (wrong) say(wrong);
    pthread_mutex_lock(&door);
    if (wanted && !atomic_load(&given_up)) models = all;
    broken = !all && !atomic_load(&given_up);
    preparing = NO;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&door);
}

uint32_t op_neural_open(const char *path, size_t len, uint32_t wait_ms) {
    @autoreleasepool {
        NSString *folder = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
        if (!folder) return 0;
        const BOOL made = is_made(folder);
        pthread_mutex_lock(&door);
        wanted = YES;
        if (!models && !preparing && !broken) {
            preparing = YES;
            atomic_store(&given_up, false);
            dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{ @autoreleasepool { prepare(folder); } });
        }
        struct timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += wait_ms / 1000;
        while (made && preparing && !models) if (pthread_cond_timedwait(&changed, &door, &until)) break;
        const BOOL ready = models != nil;
        pthread_mutex_unlock(&door);
        return ready;
    }
}

uint32_t op_neural_is_open(void) {
    pthread_mutex_lock(&door);
    const BOOL ready = models != nil;
    pthread_mutex_unlock(&door);
    return ready;
}

void op_neural_close(void) {
    op_neural_end();
    @autoreleasepool {
        pthread_mutex_lock(&door);
        NSArray *old = models;
        models = nil;
        wanted = NO;
        pthread_mutex_unlock(&door);
        old = nil;
    }
}

void op_neural_forget(void) {
    atomic_store(&given_up, true);
    op_neural_close();
    pthread_mutex_lock(&door);
    broken = NO;
    pthread_mutex_unlock(&door);
}

// Hearing a song

@interface Song : NSObject {
@public
    NSArray<MLModel *> *parts;
    NSData *sound;
    size_t count, pieces, taken, width;
    uint32_t *letters;
    // Each piece's steps, which are for `next` to free.
    float **rows;
    atomic_bool stopped, failed;
    dispatch_semaphore_t room, done;
    dispatch_group_t work;
}
@end
@implementation Song
- (void)dealloc {
    for (size_t k = 0; k < pieces; k++) free(rows[k]);
    free(rows);
    free(letters);
}
@end

static Song *song;

// Where piece `k` begins. The last one ends with the song.
static size_t start_of(const Song *s, size_t k) {
    if (s->count <= NEURAL_SOUND) return 0;
    return MIN(k * HOP, (s->count - NEURAL_SOUND) / STEP * STEP);
}

static size_t first_step(const Song *s, size_t k) { return k == 0 ? 0 : start_of(s, k) / STEP + CONTEXT; }

// How many steps of piece `k` are kept, up to where the next one takes over.
static size_t steps_of(const Song *s, size_t k) {
    const size_t all = s->count < NEURAL_SOUND ? (MAX(s->count, (size_t)RATE) - 80) / STEP : start_of(s, s->pieces - 1) / STEP + NEURAL_STEPS;
    return (k + 1 < s->pieces ? first_step(s, k + 1) : all) - first_step(s, k);
}

static void fail(Song *s, NSString *text) {
    if (!atomic_exchange(&s->failed, true)) say(text);
}

static MLMultiArray *run(Song *s, MLModel *m, MLMultiArray *x) {
    NSError *e = nil;
    MLDictionaryFeatureProvider *in = x ? [[MLDictionaryFeatureProvider alloc] initWithDictionary:@{@"x" : [MLFeatureValue featureValueWithMultiArray:x]} error:&e] : nil;
    id<MLFeatureProvider> out = in ? [m predictionFromFeatures:in error:&e] : nil;
    MLMultiArray *y = [out featureValueForName:m.modelDescription.outputDescriptionsByName.allKeys.firstObject].multiArrayValue;
    if (!y) fail(s, e.localizedDescription ?: @"the model gave no answer");
    return y;
}

// Piece `k`, as loud as the model learned it, folded into rows that share a little.
static MLMultiArray *folded(Song *s, size_t k) {
    const size_t at = start_of(s, k), n = MIN(s->count - at, (size_t)NEURAL_SOUND);
    float *z = calloc(NEURAL_SOUND, sizeof(float)), mean = 0, power = 0;
    if (!z) return nil;
    const float *from = (const float *)s->sound.bytes + at;
    vDSP_meanv(from, 1, &mean, n);
    mean = -mean;
    vDSP_vsadd(from, 1, &mean, z, 1, n);
    vDSP_measqv(z, 1, &power, n);
    const float by = 1.0f / sqrtf(power + 1e-5f);
    vDSP_vsmul(z, 1, &by, z, 1, n);
    MLMultiArray *x = [[MLMultiArray alloc] initWithShape:@[@1, @1, @(NEURAL_ROWS), @(NEURAL_ROW)] dataType:MLMultiArrayDataTypeFloat16 error:nil];
    [x getMutableBytesWithHandler:^(void *p, NSInteger size, NSArray<NSNumber *> *strides) {
        (void)size;
        const NSInteger down = strides[2].integerValue, along = strides[3].integerValue;
        for (size_t h = 0; h < NEURAL_ROWS; h++) {
            _Float16 *y = (_Float16 *)p + (NSInteger)h * down;
            for (size_t i = 0; i < NEURAL_ROW; i++) y[(NSInteger)i * along] = (_Float16)z[MIN(h * NEURAL_ROW_HOP + i, (size_t)NEURAL_SOUND - 1)];
        }
    }];
    free(z);
    return x;
}

// Keeps what is asked of piece `k`, as `step` in listener.c does: logarithms of shares of all the tokens.
static float *kept(Song *s, MLMultiArray *y, size_t k) {
    if (y.dataType != MLMultiArrayDataTypeFloat16 || y.shape.count != 4 || y.shape[1].intValue != NEURAL_TOKENS || y.shape[3].intValue != NEURAL_STEPS) return NULL;
    const size_t skip = first_step(s, k) - start_of(s, k) / STEP, take = steps_of(s, k), width = s->width;
    float *out = malloc(take * width * sizeof(float));
    if (!out) return NULL;
    const NSInteger down = y.strides[1].integerValue, along = y.strides[3].integerValue;
    [y getBytesWithHandler:^(const void *bytes, NSInteger size) {
        (void)size;
        const _Float16 *raw = bytes;
        float most[NEURAL_STEPS], sum[NEURAL_STEPS] = {0}, x[NEURAL_STEPS], share[NEURAL_STEPS];
        const int n = NEURAL_STEPS;
        for (int t = 0; t < n; t++) most[t] = -INFINITY;
        for (NSInteger q = 0; q < NEURAL_TOKENS; q++) {
            const _Float16 *r = raw + q * down;
            for (int t = 0; t < n; t++) { const float v = r[t * along]; most[t] = v > most[t] ? v : most[t]; }
        }
        for (NSInteger q = 0; q < NEURAL_TOKENS; q++) {
            const _Float16 *r = raw + q * down;
            for (int t = 0; t < n; t++) x[t] = (float)r[t * along] - most[t];
            vvexpf(share, x, &n);
            for (int t = 0; t < n; t++) sum[t] += share[t];
        }
        vvlogf(sum, sum, &n);
        for (size_t t = 0; t < take; t++) {
            const size_t at = t + skip;
            for (size_t i = 0; i + 1 < width; i++) {
                const uint32_t q = s->letters[i];
                out[t * width + i] = q < NEURAL_TOKENS ? (float)raw[(NSInteger)q * down + (NSInteger)at * along] - most[at] - sum[at] : -30.0f;
            }
            out[t * width + width - 1] = -sum[at];
        }
    }];
    return out;
}

static BOOL over(Song *s) { return atomic_load(&s->stopped) || atomic_load(&s->failed); }

static void hear(Song *s) {
    dispatch_queue_attr_t calm = dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_UTILITY, 0);
    dispatch_queue_t engine = dispatch_queue_create("ownplayer.neural", calm), last = dispatch_queue_create("ownplayer.neural.rows", calm);
    for (size_t k = 0; k < s->pieces; k++) @autoreleasepool {
        dispatch_semaphore_wait(s->room, DISPATCH_TIME_FOREVER);
        if (over(s)) { dispatch_semaphore_signal(s->room); dispatch_semaphore_signal(s->done); continue; }
        MLMultiArray *x = run(s, s->parts[0], folded(s, k));
        dispatch_group_async(s->work, engine, ^{ @autoreleasepool {
            MLMultiArray *y = x;
            for (NSUInteger n = 1; n < s->parts.count && y && !over(s); n++) y = run(s, s->parts[n], y);
            dispatch_group_async(s->work, last, ^{ @autoreleasepool {
                if (!over(s) && !(s->rows[k] = kept(s, y, k))) fail(s, @"the model answers in another shape");
                dispatch_semaphore_signal(s->room);
                dispatch_semaphore_signal(s->done);
            } });
        } });
    }
}

int64_t op_neural_begin(const float *samples, size_t count, const uint32_t *letters, size_t letter_count) {
    op_neural_end();
    @autoreleasepool {
        pthread_mutex_lock(&door);
        NSArray<MLModel *> *all = models;
        pthread_mutex_unlock(&door);
        if (!all || !count) return 0;
        Song *s = [Song new];
        s->parts = all;
        s->sound = [NSData dataWithBytes:samples length:count * sizeof(float)];
        s->count = count;
        s->width = letter_count + 1;
        size_t n = 1;
        if (count > NEURAL_SOUND) for (const size_t end = start_of(s, SIZE_MAX / HOP); start_of(s, n - 1) < end;) n++;
        s->letters = malloc(MAX(letter_count, (size_t)1) * sizeof *letters);
        s->rows = calloc(n, sizeof *s->rows);
        if (!s->sound || !s->letters || !s->rows) { say(@"there is not enough memory"); return FAILED; }
        s->pieces = n;
        memcpy(s->letters, letters, letter_count * sizeof *letters);
        // One that is let go below the number it began with ends the program, so it begins with none.
        s->room = dispatch_semaphore_create(0);
        for (int i = 0; i < UNDER_WAY; i++) dispatch_semaphore_signal(s->room);
        s->done = dispatch_semaphore_create(0);
        s->work = dispatch_group_create();
        song = s;
        dispatch_group_async(s->work, dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{ hear(s); });
        return (int64_t)n;
    }
}

int64_t op_neural_next(float *out, size_t cap) {
    Song *s = song;
    if (!s || s->taken >= s->pieces) { say(@"no song is being heard"); return FAILED; }
    const size_t k = s->taken++;
    dispatch_semaphore_wait(s->done, DISPATCH_TIME_FOREVER);
    if (atomic_load(&s->failed) || !s->rows[k]) {
        // The rest of this run goes without it.
        pthread_mutex_lock(&door);
        broken = YES;
        models = nil;
        pthread_mutex_unlock(&door);
        return FAILED;
    }
    const size_t steps = steps_of(s, k), n = steps * s->width;
    if (n > cap) { say(@"no room for the answer"); return TOO_SMALL; }
    memcpy(out, s->rows[k], n * sizeof(float));
    free(s->rows[k]);
    s->rows[k] = NULL;
    return (int64_t)steps;
}

void op_neural_end(void) {
    Song *s = song;
    if (!s) return;
    atomic_store(&s->stopped, true);
    dispatch_group_wait(s->work, DISPATCH_TIME_FOREVER);
    song = nil;
}

uint32_t op_neural_rest(void) {
    @autoreleasepool {
        if (NSProcessInfo.processInfo.thermalState >= NSProcessInfoThermalStateSerious) return 2;
        CFTypeRef all = IOPSCopyPowerSourcesInfo();
        CFStringRef from = all ? IOPSGetProvidingPowerSourceType(all) : NULL;
        const BOOL battery = from && CFEqual(from, CFSTR("Battery Power"));
        if (all) CFRelease(all);
        return battery ? 1 : 0;
    }
}
