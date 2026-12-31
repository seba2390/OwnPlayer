// The packages are Core ML programs in half precision, laid out for the Neural Engine: channels first, one row of steps,
// every matrix a convolution of width 1, and every head of attention by itself. See docs/COMPONENTS.md.
#include "neural_parts.h"

#if defined(__APPLE__) || defined(NEURAL_CHECK)

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

// Protocol buffers, which both formats are written in

typedef struct {
    uint8_t *p;
    size_t n, cap;
    int lost;
} Buf;

static void raw(Buf *b, const void *from, size_t n) {
    if (b->lost || !n) return;
    if (b->n + n > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 64;
        while (cap < b->n + n) cap *= 2;
        uint8_t *p = realloc(b->p, cap);
        if (!p) { b->lost = 1; return; }
        b->p = p;
        b->cap = cap;
    }
    memcpy(b->p + b->n, from, n);
    b->n += n;
}

static void vint(Buf *b, uint64_t v) {
    uint8_t out[10];
    size_t n = 0;
    while (v > 127) { out[n++] = (uint8_t)(v & 127) | 128; v >>= 7; }
    out[n++] = (uint8_t)v;
    raw(b, out, n);
}

static void num(Buf *b, int field, uint64_t v) { vint(b, (uint64_t)field << 3); vint(b, v); }
static void bytes(Buf *b, int field, const void *p, size_t n) { vint(b, (uint64_t)field << 3 | 2); vint(b, n); raw(b, p, n); }
static void text(Buf *b, int field, const char *s) { bytes(b, field, s, strlen(s)); }
// Takes `child` along and frees it.
static void put(Buf *b, int field, Buf child) {
    bytes(b, field, child.p, child.n);
    b->lost |= child.lost;
    free(child.p);
}

typedef struct { const uint8_t *p, *end; } Span;
typedef struct { int field, wire; uint64_t v; Span s; } Item;

static int vread(Span *s, uint64_t *v) {
    *v = 0;
    for (int shift = 0; s->p < s->end && shift < 64; shift += 7) {
        const uint8_t c = *s->p++;
        *v |= (uint64_t)(c & 127) << shift;
        if (c < 128) return 1;
    }
    return 0;
}

static int next(Span *s, Item *it) {
    uint64_t key, n;
    if (s->p >= s->end || !vread(s, &key)) return 0;
    it->field = (int)(key >> 3);
    it->wire = (int)(key & 7);
    if (it->wire == 0) return vread(s, &it->v);
    if (it->wire == 2) { if (!vread(s, &n)) return 0; } else n = it->wire == 5 ? 4 : 8;
    if (n > (uint64_t)(s->end - s->p)) return 0;
    it->s = (Span){s->p, s->p + n};
    s->p += n;
    return 1;
}

static int is(Span s, const char *t) { return (size_t)(s.end - s.p) == strlen(t) && !memcmp(s.p, t, strlen(t)); }

// The model that is read

enum { FLOAT = 1, UINT8 = 2, INT8 = 3 };
typedef struct { Span name, data; int type, rank; size_t shape[4]; uint64_t lone; } Tensor;
typedef struct { Span in[4], out, name, op; int ins; } Node;
typedef struct { Tensor *tensors; Node *nodes; size_t tensor_count, node_count; } Net;

static Tensor read_tensor(Span s) {
    Tensor t = {0};
    Item it, x;
    while (next(&s, &it)) {
        if (it.field == 1 && it.wire == 0) { if (t.rank < 4) t.shape[t.rank++] = it.v; }
        else if (it.field == 1) { while (t.rank < 4 && vread(&it.s, &x.v)) t.shape[t.rank++] = x.v; }
        else if (it.field == 2) t.type = (int)it.v;
        else if (it.field == 8) t.name = it.s;
        else if (it.field == 9 || (it.field == 4 && it.wire == 2)) t.data = it.s;
        // A lone whole number may stand in a field of its own.
        else if (it.field == 5) { if (it.wire == 0) t.lone = it.v; else vread(&it.s, &t.lone); }
    }
    return t;
}

static Node read_node(Span s) {
    Node n = {0};
    Item it;
    while (next(&s, &it)) {
        if (it.field == 1 && n.ins < 4) n.in[n.ins++] = it.s;
        else if (it.field == 2 && !n.out.p) n.out = it.s;
        else if (it.field == 3) n.name = it.s;
        else if (it.field == 4) n.op = it.s;
    }
    return n;
}

static int read_net(Span file, Net *net) {
    Item it;
    Span graph = {0};
    while (next(&file, &it)) if (it.field == 7) graph = it.s;
    size_t tensors = 0, nodes = 0;
    for (Span s = graph; next(&s, &it);) { tensors += it.field == 5; nodes += it.field == 1; }
    net->tensors = calloc(tensors + 1, sizeof(Tensor));
    net->nodes = calloc(nodes + 1, sizeof(Node));
    if (!net->tensors || !net->nodes) return 0;
    for (Span s = graph; next(&s, &it);) {
        if (it.field == 5) net->tensors[net->tensor_count++] = read_tensor(it.s);
        if (it.field == 1) net->nodes[net->node_count++] = read_node(it.s);
    }
    return tensors > 0 && nodes > 0;
}

// The program that is written

// A value in the program: its name, and its size once it is known.
typedef struct { char name[16]; size_t shape[4]; } Value;
typedef struct {
    Net net;
    Buf ops;
    FILE *weights;
    uint64_t at;
    uint32_t files;
    int count;
    char *why;
    size_t why_cap;
    int failed;
} Maker;

static void fail(Maker *m, const char *form, ...) {
    if (m->failed) return;
    m->failed = 1;
    va_list args;
    va_start(args, form);
    vsnprintf(m->why, m->why_cap, form, args);
    va_end(args);
}

static const Tensor *tensor(Maker *m, const char *name) {
    for (size_t i = 0; i < m->net.tensor_count; i++) if (is(m->net.tensors[i].name, name)) return &m->net.tensors[i];
    fail(m, "the model has no %s", name);
    return NULL;
}

static const Tensor *tensor_at(Maker *m, Span name) {
    for (size_t i = 0; i < m->net.tensor_count; i++) {
        const Span n = m->net.tensors[i].name;
        if (n.end - n.p == name.end - name.p && !memcmp(n.p, name.p, (size_t)(n.end - n.p))) return &m->net.tensors[i];
    }
    return NULL;
}

static const Node *node_named(Maker *m, const char *name) {
    for (size_t i = 0; i < m->net.node_count; i++) if (is(m->net.nodes[i].name, name)) return &m->net.nodes[i];
    fail(m, "the model has no step %s", name);
    return NULL;
}

// What the step that writes `out` takes from the file.
static const Tensor *taken_by(Maker *m, const char *out) {
    for (size_t i = 0; i < m->net.node_count; i++) {
        const Node *n = &m->net.nodes[i];
        if (!is(n->out, out)) continue;
        for (int k = 0; k < n->ins; k++) if (tensor_at(m, n->in[k])) return tensor_at(m, n->in[k]);
    }
    fail(m, "the model has no weights for %s", out);
    return NULL;
}

enum { F16 = 10, I32 = 23, YES_NO = 1, STR = 2 };

static Buf type_of(int kind, const size_t *shape, int rank) {
    Buf t = {0}, out = {0};
    num(&t, 1, (uint64_t)kind);
    num(&t, 2, (uint64_t)rank);
    for (int i = 0; i < rank; i++) {
        Buf size = {0}, dim = {0};
        num(&size, 1, shape[i]);
        put(&dim, 1, size);
        put(&t, 3, dim);
    }
    put(&out, 1, t);
    return out;
}

static Buf named(const char *name, int kind, const size_t *shape, int rank) {
    Buf b = {0};
    text(&b, 1, name);
    put(&b, 2, type_of(kind, shape, rank));
    return b;
}

static Buf entry(const char *key, Buf value) {
    Buf b = {0};
    text(&b, 1, key);
    put(&b, 2, value);
    return b;
}

// A value that stands in the program itself. `field` is where its kind of number goes.
static Buf inside(int kind, const size_t *shape, int rank, int field, Buf packed) {
    Buf list = {0}, tensor = {0}, value = {0}, out = {0};
    put(&list, 1, packed);
    put(&tensor, field, list);
    put(&value, 1, tensor);
    put(&out, 2, type_of(kind, shape, rank));
    put(&out, 3, value);
    return out;
}

static Buf inside_text(const char *s) {
    Buf b = {0};
    raw(&b, s, strlen(s));
    return inside(STR, NULL, 0, 4, b);
}

static Value constant(Maker *m, int kind, const size_t *shape, int rank, Buf value) {
    Value v = {0};
    snprintf(v.name, sizeof v.name, "k%d", ++m->count);
    Buf op = {0};
    text(&op, 1, "const");
    put(&op, 3, named(v.name, kind, shape, rank));
    put(&op, 5, entry("name", inside_text(v.name)));
    put(&op, 5, entry("val", value));
    put(&m->ops, 3, op);
    return v;
}

static Value a_text(Maker *m, const char *s) { return constant(m, STR, NULL, 0, inside_text(s)); }
static Value a_flag(Maker *m, int on) { Buf b = {0}; vint(&b, on != 0); return constant(m, YES_NO, NULL, 0, inside(YES_NO, NULL, 0, 3, b)); }
static Value a_share(Maker *m, float x) { Buf b = {0}; const _Float16 h = (_Float16)x; raw(&b, &h, 2); return constant(m, F16, NULL, 0, inside(F16, NULL, 0, 7, b)); }
static Value a_count(Maker *m, int n) { Buf b = {0}; vint(&b, (uint64_t)n); return constant(m, I32, NULL, 0, inside(I32, NULL, 0, 2, b)); }
static Value counts(Maker *m, int n, const int *all) {
    Buf b = {0};
    for (int i = 0; i < n; i++) vint(&b, (uint64_t)all[i]);
    const size_t shape[] = {(size_t)n};
    return constant(m, I32, shape, 1, inside(I32, shape, 1, 2, b));
}
#define COUNTS(m, ...) counts(m, sizeof((int[]){__VA_ARGS__}) / sizeof(int), (int[]){__VA_ARGS__})

static void weigh(Maker *m, const void *p, size_t n) {
    if (!m->failed && n && fwrite(p, 1, n, m->weights) != n) fail(m, "the disk may be full");
    m->at += n;
}

// Weights stand in a file of their own, each behind a line that says how long they are.
static Value weights(Maker *m, const _Float16 *x, const size_t *shape, int rank) {
    static const uint8_t none[64];
    size_t n = 1;
    for (int i = 0; i < rank; i++) n *= shape[i];
    if (m->at % 64) weigh(m, none, 64 - m->at % 64);
    const uint64_t at = m->at;
    struct { uint32_t mark, kind; uint64_t size, data; uint8_t rest[40]; } head = {0xDEADBEEF, 1, n * 2, at + 64, {0}};
    weigh(m, &head, sizeof head);
    weigh(m, x, n * 2);
    m->files++;
    Buf place = {0}, value = {0};
    text(&place, 1, "@model_path/weights/weight.bin");
    num(&place, 2, at);
    put(&value, 2, type_of(F16, shape, rank));
    put(&value, 5, place);
    return constant(m, F16, shape, rank, value);
}

static size_t size_of(const Tensor *t) {
    size_t n = 1;
    for (int i = 0; i < t->rank; i++) n *= t->shape[i];
    return n;
}

static float float_at(const Tensor *t, size_t i) { float x; memcpy(&x, t->data.p + i * 4, 4); return x; }

static int has_floats(Maker *m, const Tensor *t) {
    if (t && t->type == FLOAT && (size_t)(t->data.end - t->data.p) == size_of(t) * 4) return 1;
    fail(m, "the model keeps its weights in another way");
    return 0;
}

// Floating-point weights as they are. A filter of rank 3 becomes one of rank 4 that is 1 high, and only the `wide` steps
// from `from` on are taken.
static Value floats(Maker *m, const Tensor *t, size_t from, size_t wide) {
    if (!has_floats(m, t)) return (Value){0};
    const size_t row = t->rank == 3 ? t->shape[2] : size_of(t), rows = t->rank == 3 ? t->shape[0] * t->shape[1] : 1, take = t->rank == 3 && wide ? wide : row;
    _Float16 *x = malloc(rows * take * 2);
    if (!x || from + take > row) { free(x); fail(m, "there is not enough memory"); return (Value){0}; }
    for (size_t r = 0; r < rows; r++) for (size_t i = 0; i < take; i++) x[r * take + i] = (_Float16)float_at(t, r * row + from + i);
    const size_t shape[] = {t->shape[0], t->shape[1], 1, take};
    const Value v = weights(m, x, shape, t->rank == 3 ? 4 : 1);
    free(x);
    return v;
}

static Value zeros(Maker *m, size_t n) {
    _Float16 *x = calloc(n, 2);
    if (!x) { fail(m, "there is not enough memory"); return (Value){0}; }
    const Value v = weights(m, x, &n, 1);
    free(x);
    return v;
}

// The matrix of the step `name`, turned from whole numbers back to what they stand for, as a filter 1 wide.
static Value matrix(Maker *m, const char *name, size_t *out) {
    char full[96];
    snprintf(full, sizeof full, "/model/%s/MatMul_quant", name);
    const Node *n = node_named(m, full);
    const Tensor *q = n && n->ins == 4 ? tensor_at(m, n->in[1]) : NULL, *zero = q ? tensor_at(m, n->in[3]) : NULL, *scale = NULL;
    if (q) {
        // "x_quantized" goes with "x_scale".
        const int stem = (int)(n->in[1].end - n->in[1].p) - 10;
        char by[96];
        snprintf(by, sizeof by, "%.*s_scale", stem > 0 ? stem : 0, (const char *)n->in[1].p);
        scale = tensor(m, by);
    }
    if (!q || !zero || !scale || q->rank != 2 || (q->type != UINT8 && q->type != INT8) || (size_t)(q->data.end - q->data.p) != size_of(q) || size_of(zero) != 1 || size_of(scale) != 1 || !has_floats(m, scale)) {
        fail(m, "the model keeps %s in another way", name);
        return (Value){0};
    }
    const uint8_t at_rest = zero->data.p && zero->data.p < zero->data.end ? *zero->data.p : (uint8_t)zero->lone;
    const float by = float_at(scale, 0), none = q->type == INT8 ? (float)(int8_t)at_rest : (float)at_rest;
    // There are only 256 different weights.
    _Float16 value[256];
    for (int i = 0; i < 256; i++) value[i] = (_Float16)(((q->type == INT8 ? (float)(int8_t)i : (float)i) - none) * by);
    const size_t in = q->shape[0], wide = q->shape[1], shape[] = {wide, in, 1, 1};
    _Float16 *x = malloc(in * wide * 2);
    if (!x) { fail(m, "there is not enough memory"); return (Value){0}; }
    for (size_t i = 0; i < in; i++) for (size_t o = 0; o < wide; o++) x[o * in + i] = value[q->data.p[i * wide + o]];
    const Value v = weights(m, x, shape, 4);
    free(x);
    *out = wide;
    return v;
}

// One step of the program. Its values are made before it, in the order they are given.
typedef struct { const char *kind; char name[16]; Buf in; } Step;

static Step begin(Maker *m, const char *kind) {
    Step s = {kind, "", {0}};
    snprintf(s.name, sizeof s.name, "v%d", ++m->count);
    return s;
}

static void give(Step *s, const char *key, Value v) {
    Buf ref = {0}, arg = {0};
    text(&ref, 1, v.name);
    put(&arg, 1, ref);
    put(&s->in, 2, entry(key, arg));
}

static Value end(Maker *m, Step s, size_t a, size_t b, size_t c, size_t d) {
    Value v = {"", {a, b, c, d}};
    memcpy(v.name, s.name, sizeof v.name);
    Buf op = {0};
    text(&op, 1, s.kind);
    raw(&op, s.in.p, s.in.n);
    op.lost |= s.in.lost;
    free(s.in.p);
    put(&op, 3, named(v.name, F16, v.shape, 4));
    put(&op, 5, entry("name", inside_text(v.name)));
    put(&m->ops, 3, op);
    return v;
}

static Value same(Maker *m, Step s, Value x) { return end(m, s, x.shape[0], x.shape[1], x.shape[2], x.shape[3]); }

static Value norm(Maker *m, Value x, const Tensor *by, const Tensor *plus) {
    Step s = begin(m, "layer_norm");
    give(&s, "x", x);
    give(&s, "axes", COUNTS(m, 1));
    give(&s, "gamma", floats(m, by, 0, 0));
    give(&s, "beta", floats(m, plus, 0, 0));
    give(&s, "epsilon", a_share(m, 1e-5f));
    return same(m, s, x);
}

static Value norm_named(Maker *m, Value x, const char *name) {
    char by[96], plus[96];
    snprintf(by, sizeof by, "%s.weight", name);
    snprintf(plus, sizeof plus, "%s.bias", name);
    return norm(m, x, tensor(m, by), tensor(m, plus));
}

static Value gelu(Maker *m, Value x) {
    Step s = begin(m, "gelu");
    give(&s, "x", x);
    give(&s, "mode", a_text(m, "EXACT"));
    return same(m, s, x);
}

static Value add(Maker *m, Value x, Value y) {
    Step s = begin(m, "add");
    give(&s, "x", x);
    give(&s, "y", y);
    return same(m, s, x);
}

static void give_filter(Maker *m, Step *s, int stride, int groups) {
    give(s, "strides", COUNTS(m, 1, stride));
    give(s, "pad_type", a_text(m, "custom"));
    give(s, "pad", COUNTS(m, 0, 0, 0, 0));
    give(s, "dilations", COUNTS(m, 1, 1));
    give(s, "groups", a_count(m, groups));
}

// A matrix product with something added.
static Value linear_as(Maker *m, Value x, const char *matrix_name, const char *bias, const char *name) {
    Step s = begin(m, "conv");
    if (name) snprintf(s.name, sizeof s.name, "%s", name);
    size_t wide = 0;
    give(&s, "x", x);
    give(&s, "weight", matrix(m, matrix_name, &wide));
    give(&s, "bias", floats(m, tensor(m, bias), 0, 0));
    give_filter(m, &s, 1, 1);
    return end(m, s, x.shape[0], wide, x.shape[2], x.shape[3]);
}

static Value linear(Maker *m, Value x, int layer, const char *part) {
    char name[96], bias[96];
    snprintf(name, sizeof name, "encoder/layers.%d/%s", layer, part);
    snprintf(bias, sizeof bias, "model.encoder.layers.%d.%s.bias", layer, part);
    for (char *c = bias; *c; c++) if (*c == '/') *c = '.';
    return linear_as(m, x, name, bias, NULL);
}

static Value filter(Maker *m, Value x, const Tensor *w, size_t from, size_t wide, const Tensor *bias, int stride, int groups) {
    if (!w || w->rank != 3) { fail(m, "the model has another filter"); return x; }
    if (!wide) wide = w->shape[2];
    Step s = begin(m, "conv");
    give(&s, "x", x);
    give(&s, "weight", floats(m, w, from, wide));
    give(&s, "bias", bias ? floats(m, bias, 0, 0) : zeros(m, w->shape[0]));
    give_filter(m, &s, stride, groups);
    return end(m, s, x.shape[0], w->shape[0], x.shape[2], (x.shape[3] - wide) / (size_t)stride + 1);
}

static Value reshape(Maker *m, Value x, int channels) {
    Step s = begin(m, "reshape");
    give(&s, "x", x);
    give(&s, "shape", COUNTS(m, 1, channels, 1, NEURAL_STEPS));
    return end(m, s, 1, (size_t)channels, 1, NEURAL_STEPS);
}

static Value slice(Maker *m, Value x, int channel, int channels, int step, int steps) {
    Step s = begin(m, "slice_by_index");
    give(&s, "x", x);
    give(&s, "begin", COUNTS(m, 0, channel, 0, step));
    give(&s, "end", COUNTS(m, 1, channel + channels, 1, step + steps));
    return end(m, s, 1, (size_t)channels, 1, (size_t)steps);
}

static Value turn(Maker *m, Value x, int a, int b, int c, int d) {
    Step s = begin(m, "transpose");
    give(&s, "x", x);
    give(&s, "perm", COUNTS(m, a, b, c, d));
    return end(m, s, x.shape[a], x.shape[b], x.shape[c], x.shape[d]);
}

static Value product(Maker *m, Value x, Value y, int turned, size_t rows, size_t columns) {
    Step s = begin(m, "matmul");
    give(&s, "x", x);
    give(&s, "y", y);
    give(&s, "transpose_x", a_flag(m, 0));
    give(&s, "transpose_y", a_flag(m, turned));
    return end(m, s, 1, 1, rows, columns);
}

enum { HEADS = 16, HEAD = 64, WIDE = 1024 };

static Value head(Maker *m, Value q, Value k, Value v, int n) {
    q = turn(m, slice(m, q, HEAD * n, HEAD, 0, NEURAL_STEPS), 0, 2, 3, 1);
    k = turn(m, slice(m, k, HEAD * n, HEAD, 0, NEURAL_STEPS), 0, 2, 1, 3);
    v = turn(m, slice(m, v, HEAD * n, HEAD, 0, NEURAL_STEPS), 0, 2, 1, 3);
    Step less = begin(m, "mul");
    give(&less, "x", q);
    give(&less, "y", a_share(m, 0.125f));
    const Value heard = product(m, same(m, less, q), k, 0, NEURAL_STEPS, NEURAL_STEPS);
    Step share = begin(m, "softmax");
    give(&share, "x", heard);
    give(&share, "axis", a_count(m, 3));
    return turn(m, product(m, v, same(m, share, heard), 1, HEAD, NEURAL_STEPS), 0, 2, 1, 3);
}

static Value attention(Maker *m, Value x, int layer) {
    const Value q = linear(m, x, layer, "self_attn/q_proj"), k = linear(m, x, layer, "self_attn/k_proj"), v = linear(m, x, layer, "self_attn/v_proj");
    Value heads[HEADS];
    for (int n = 0; n < HEADS; n++) heads[n] = head(m, q, k, v, n);
    Step s = begin(m, "concat");
    Buf all = {0};
    for (int n = 0; n < HEADS; n++) { Buf ref = {0}; text(&ref, 1, heads[n].name); put(&all, 1, ref); }
    put(&s.in, 2, entry("values", all));
    give(&s, "axis", a_count(m, 1));
    give(&s, "interleave", a_flag(m, 0));
    return linear(m, reshape(m, end(m, s, 1, WIDE, 1, NEURAL_STEPS), WIDE), layer, "self_attn/output_proj");
}

static Value layer(Maker *m, Value x, int n) {
    char name[96];
    snprintf(name, sizeof name, "model.encoder.layers.%d.self_attn_layer_norm", n);
    x = add(m, x, attention(m, norm_named(m, x, name), n));
    snprintf(name, sizeof name, "model.encoder.layers.%d.ffn_layer_norm", n);
    return add(m, x, linear(m, gelu(m, linear(m, norm_named(m, x, name), n, "ffn/inner_proj")), n, "ffn/output_proj"));
}

static Value front(Maker *m, Value x) {
    static const int strides[] = {5, 2, 2, 2, 2, 2, 2};
    for (int i = 0; i < 7; i++) {
        char w[96], b[96], by[96], plus[96];
        snprintf(w, sizeof w, "model.encoder_frontend.feature_extractor.layers.%d.conv.weight", i);
        snprintf(b, sizeof b, "model.encoder_frontend.feature_extractor.layers.%d.conv.bias", i);
        snprintf(by, sizeof by, "/model/feature_extractor/layers/layers.%d/layer_norm/Mul_output_0", i);
        snprintf(plus, sizeof plus, "/model/feature_extractor/layers/layers.%d/layer_norm/Add_1_output_0", i);
        x = filter(m, x, tensor(m, w), 0, 0, tensor(m, b), strides[i], 1);
        x = gelu(m, norm(m, x, taken_by(m, by), taken_by(m, plus)));
    }
    if (x.shape[2] * x.shape[3] != NEURAL_STEPS) fail(m, "the model hears in other steps");
    return norm_named(m, reshape(m, x, 512), "model.encoder_frontend.post_extract_layer_norm");
}

// Where a step is among the others. The Neural Engine takes no filter of 128 steps, so it is eight of 16, each on the
// steps moved along.
static Value placed(Maker *m, Value x) {
    const Tensor *w = taken_by(m, "/model/pos_encoder/conv/Conv_output_0"), *b = tensor(m, "model.encoder_frontend.pos_encoder.conv.bias");
    Step s = begin(m, "pad");
    give(&s, "x", x);
    give(&s, "pad", COUNTS(m, 0, 0, 0, 0, 0, 0, 64, 63));
    give(&s, "mode", a_text(m, "constant"));
    give(&s, "constant_val", a_share(m, 0.0f));
    const Value wide = end(m, s, 1, WIDE, 1, NEURAL_STEPS + 127);
    Value sum = {0};
    for (int i = 0; i < 8; i++) {
        const Value part = filter(m, slice(m, wide, 0, WIDE, 16 * i, NEURAL_STEPS + 15), w, (size_t)(16 * i), 16, i ? NULL : b, 1, 16);
        sum = i ? add(m, sum, part) : part;
    }
    return add(m, x, gelu(m, sum));
}

static Buf described(const char *name, const size_t *shape) {
    Buf array = {0}, type = {0}, out = {0};
    for (int i = 0; i < 4; i++) num(&array, 1, shape[i]);
    num(&array, 2, 65552);
    put(&type, 5, array);
    text(&out, 1, name);
    put(&out, 3, type);
    return out;
}

static const char MANIFEST[] =
    "{\"fileFormatVersion\": \"1.0.0\", \"itemInfoEntries\": {\"A\": {\"author\": \"com.apple.CoreML\", \"description\": \"m\", \"name\": \"model.mlmodel\", \"path\": \"com.apple.CoreML/model.mlmodel\"}, "
    "\"B\": {\"author\": \"com.apple.CoreML\", \"description\": \"w\", \"name\": \"weights\", \"path\": \"com.apple.CoreML/weights\"}}, \"rootModelIdentifier\": \"A\"}";

static void write_file(Maker *m, const char *folder, const char *name, const void *p, size_t n) {
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = m->failed ? NULL : fopen(path, "wb");
    const int good = f && fwrite(p, 1, n, f) == n;
    if ((f && fclose(f)) || !good) fail(m, "%s can't be written: %s", name, strerror(errno));
}

static void make(Maker *m, const char *folder, int n) {
    Value x = {"x", {1, 1, NEURAL_ROWS, NEURAL_ROW}};
    if (n == 1) x = (Value){"x", {1, 512, 1, NEURAL_STEPS}};
    if (n > 1) x = (Value){"x", {1, WIDE, 1, NEURAL_STEPS}};
    const Value in = x;
    if (n == 0) x = front(m, x);
    if (n == 1) x = placed(m, linear_as(m, x, "model_dim_proj", "model.encoder_frontend.model_dim_proj.bias", NULL));
    if (n > 0) for (int i = 0; i < 4 && !m->failed; i++) x = layer(m, x, (n - 1) * 4 + i);
    if (n == NEURAL_PARTS - 1) x = linear_as(m, norm_named(m, x, "model.encoder.layer_norm"), "final_proj", "model.final_proj.bias", "logits");
    Buf block = {0}, program = {0}, function = {0}, about = {0}, model = {0};
    text(&block, 2, x.name);
    raw(&block, m->ops.p, m->ops.n);
    block.lost |= m->ops.lost;
    put(&function, 1, named(in.name, F16, in.shape, 4));
    text(&function, 2, "CoreML7");
    put(&function, 3, entry("CoreML7", block));
    num(&program, 1, 1);
    put(&program, 2, entry("main", function));
    put(&about, 1, described(in.name, in.shape));
    put(&about, 10, described(x.name, x.shape));
    num(&model, 1, 8);
    put(&model, 2, about);
    put(&model, 502, program);
    if (model.lost) fail(m, "there is not enough memory");
    write_file(m, folder, "Data/com.apple.CoreML/model.mlmodel", model.p, model.n);
    write_file(m, folder, "Manifest.json", MANIFEST, sizeof MANIFEST - 1);
    free(model.p);
}

int neural_write_part(const char *onnx, const char *folder, int n, char *why, size_t cap) {
    Maker m = {.why = why, .why_cap = cap};
    why[0] = 0;
    const int file = open(onnx, O_RDONLY);
    struct stat about;
    void *all = MAP_FAILED;
    if (file >= 0 && !fstat(file, &about) && about.st_size > 0) all = mmap(NULL, (size_t)about.st_size, PROT_READ, MAP_PRIVATE, file, 0);
    if (file >= 0) close(file);
    if (all == MAP_FAILED) { fail(&m, "the model can't be read"); return -1; }
    char path[1200];
    static const char *const folders[] = {"", "/Data", "/Data/com.apple.CoreML", "/Data/com.apple.CoreML/weights"};
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof path, "%s%s", folder, folders[i]);
        if (mkdir(path, 0700)) fail(&m, "a folder can't be made: %s", strerror(errno));
    }
    strncat(path, "/weight.bin", sizeof path - strlen(path) - 1);
    if (!m.failed && !(m.weights = fopen(path, "wb"))) fail(&m, "the weights can't be written: %s", strerror(errno));
    if (!m.failed && !read_net((Span){all, (const uint8_t *)all + about.st_size}, &m.net)) fail(&m, "the model can't be read");
    if (!m.failed) {
        uint32_t head[16] = {0, 2};
        weigh(&m, head, sizeof head);
        make(&m, folder, n);
        head[0] = m.files;
        if (!m.failed && (fseek(m.weights, 0, SEEK_SET) || fwrite(head, sizeof head, 1, m.weights) != 1)) fail(&m, "the weights can't be written");
    }
    if (m.weights && fclose(m.weights)) fail(&m, "the disk may be full");
    munmap(all, (size_t)about.st_size);
    free(m.net.tensors);
    free(m.net.nodes);
    free(m.ops.p);
    return m.failed ? -1 : 0;
}

#endif
