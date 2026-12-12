#include "stream.h"

#include <stdlib.h>

struct fs_stream {
    int pending, total, finished, freed;
    int (*write)(void *, int);
    void *write_data;
    void (*done)(void *, int);
    void *done_data;
};
struct fs_holder { fs_stream *stream; int freed; };

static int made, freed, finishes, calls, answers, faults;

static void count(int *n, int by) { __atomic_add_fetch(n, by, __ATOMIC_SEQ_CST); }
static int seen(int *n) { return __atomic_load_n(n, __ATOMIC_SEQ_CST); }

fs_stream *fs_stream_new(void) {
    fs_stream *s = calloc(1, sizeof *s);
    if (!s) abort();
    count(&made, 1);
    return s;
}
void fs_stream_on_write(fs_stream *s, int (*write)(void *, int), void *userdata) { s->write = write; s->write_data = userdata; }
void fs_stream_on_done(fs_stream *s, void (*done)(void *, int), void *userdata) { s->done = done; s->done_data = userdata; }
void fs_stream_write(fs_stream *s, int n) {
    if (s->freed) { count(&faults, 1); return; }
    if (!s->finished) s->pending += n;
}

static void finish(fs_stream *s) {
    if (s->finished) return;
    s->finished = 1;
    if (s->write) { count(&calls, 1); count(&answers, s->write(s->write_data, s->pending)); }
    s->total = s->pending;
    s->pending = 0;
    if (s->done) { count(&calls, 1); s->done(s->done_data, s->total); }
}
int fs_stream_finish(fs_stream *s) {
    if (s->freed) { count(&faults, 1); return 1; }
    count(&finishes, 1);
    finish(s);
    return 0;
}
void fs_stream_free(fs_stream *s) {
    if (s->freed) { count(&faults, 1); return; }
    finish(s);
    if (s->write) { count(&calls, 1); count(&answers, s->write(s->write_data, 0)); }
    s->freed = 1;
    count(&freed, 1);
}

fs_holder *fs_holder_new(fs_stream *s) {
    fs_holder *h = calloc(1, sizeof *h);
    if (!h) abort();
    h->stream = s;
    count(&made, 1);
    return h;
}
void fs_holder_write(fs_holder *h, int n) { if (h->freed) count(&faults, 1); else fs_stream_write(h->stream, n); }
void fs_holder_free(fs_holder *h) {
    if (h->freed || h->stream->freed) count(&faults, 1);
    h->freed = 1;
    count(&freed, 1);
}

int fs_made(void) { return seen(&made); }
int fs_freed(void) { return seen(&freed); }
int fs_finishes(void) { return seen(&finishes); }
int fs_calls(void) { return seen(&calls); }
int fs_answers(void) { return seen(&answers); }
int fs_faults(void) { return seen(&faults); }
