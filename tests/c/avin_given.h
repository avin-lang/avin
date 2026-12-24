/* The C library the tests of memory given to C with the function that frees it bind: stores that keep
   what they are given, long after the call and past the store itself, and functions of each shape C
   libraries take a destroy function in. */
#ifndef AVIN_GIVEN_H
#define AVIN_GIVEN_H

#include <stddef.h>

typedef struct gv_store gv_store;
gv_store *gv_new(void);
gv_store *gv_ref(gv_store *s);
/* Gives a reference back; with the last, everything the store keeps is destroyed. */
void gv_unref(gv_store *s);
/* As `gv_unref`, on a thread of its own, which has ended when it returns. */
void gv_unref_elsewhere(gv_store *s);
/* A reference the library keeps to `s`, in place of any it kept, or null for none. */
void gv_park(gv_store *s);
/* The sum of the bytes the parked store keeps, or -1 with none parked. */
long gv_parked_sum(void);

/* How many times a destroy function was called. */
long gv_destroyed(void);

/* What a call does with what it is given. */
enum {
  GV_KEEP,      /* keeps it until the store goes, or it is replaced */
  GV_REFUSE,    /* fails, answering 7, without calling destroy */
  GV_DROP,      /* fails, answering 7, having called destroy */
  GV_ONCE,      /* reads it, calls destroy and succeeds */
  GV_ELSEWHERE  /* reads it, has another thread call destroy, and succeeds */
};

/* destroy(closure). Null data empties the store. */
int gv_set(gv_store *s, int how, const char *type, const unsigned char *data, unsigned long length,
           void (*destroy)(void *data), void *closure);
/* No closure: destroy(data). */
int gv_bind(gv_store *s, int how, const void *data, int n, void (*destroy)(void *));
/* destroy(data, closure), and the function before what it frees. */
int gv_message(gv_store *s, int how, void (*destroy)(void *data, void *hint), void *data, size_t size, void *hint);
/* destroy(info, data, size). */
int gv_provide(gv_store *s, int how, void *info, const void *data, size_t size,
               void (*release)(void *info, const void *data, size_t size));
/* An int-answering function of a typed pointer. */
int gv_typed(gv_store *s, int how, const unsigned char *data, int n, int (*destroy)(const unsigned char *data));
/* A NUL-terminated string, destroyed as itself. */
int gv_name(gv_store *s, int how, const char *name, void (*destroy)(void *));
/* Two, each with its own function. */
int gv_pair(gv_store *s, int how, const unsigned char *a, int na, void (*free_a)(void *),
            const unsigned char *b, int nb, void (*free_b)(void *));
/* A new store keeping what it is given, or null where `how` fails. */
gv_store *gv_make(int how, const unsigned char *data, int n, void *closure, void (*destroy)(void *));
/* -1 and `errno` ENOMEM where `how` fails, 0 otherwise. */
int gv_errno(gv_store *s, int how, const unsigned char *data, int n, void (*destroy)(void *));
/* Answers nothing. */
void gv_put(gv_store *s, const unsigned char *data, int n, void (*destroy)(void *));

/* The bytes the store keeps: how many, their sum, the one at `i`; -1 with none. */
long gv_length(gv_store *s);
long gv_sum(gv_store *s);
int gv_at(gv_store *s, int i);
int gv_int_at(gv_store *s, int i);
double gv_double_at(gv_store *s, int i);
long long gv_long_at(gv_store *s, int i);
/* Whether the bytes begin at an address a double and a long long may be read at. */
int gv_aligned(gv_store *s);

#endif
