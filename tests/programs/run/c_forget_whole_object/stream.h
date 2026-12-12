// A C library with a stream that calls back as Cairo's stream surfaces do: what is written to it is
// held until it is finished, and finishing it calls its write function with all of it, and then its
// done function. There is no call to take a function back: finishing the stream is the only way to
// stop its calls. Freeing a stream finishes it first, and then calls its write function once more,
// with nothing.
#ifndef STREAM_H
#define STREAM_H

typedef struct fs_stream fs_stream;
typedef struct fs_holder fs_holder;

fs_stream *fs_stream_new(void);
void fs_stream_free(fs_stream *s);
// The function answers how much it took and one more.
void fs_stream_on_write(fs_stream *s, int (*write)(void *userdata, int n), void *userdata);
void fs_stream_on_done(fs_stream *s, void (*done)(void *userdata, int total), void *userdata);
void fs_stream_write(fs_stream *s, int n);
int fs_stream_finish(fs_stream *s);

// Keeps a stream by its pointer, and writes to it.
fs_holder *fs_holder_new(fs_stream *s);
void fs_holder_free(fs_holder *h);
void fs_holder_write(fs_holder *h, int n);

// The streams and holders made and freed, the calls of `fs_stream_finish`, the calls C made of a
// function, what those calls answered in sum, and the uses of an object after it was freed.
int fs_made(void);
int fs_freed(void);
int fs_finishes(void);
int fs_calls(void);
int fs_answers(void);
int fs_faults(void);

#endif
