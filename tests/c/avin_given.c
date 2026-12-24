#include "avin_given.h"

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* What a store keeps, and how to destroy it: each shape of function is called with what it takes. */
typedef struct {
  const unsigned char *data;
  long length;
  void *closure;
  void (*one)(void *);
  void (*two)(void *, void *);
  void (*three)(void *, const void *, size_t);
  int (*typed)(const unsigned char *);
} item;

struct gv_store {
  atomic_int refs;
  item items[2];
};

static atomic_long destroyed;
static gv_store *parked;

static void destroy_item(item *x) {
  item was = *x;
  memset(x, 0, sizeof *x);
  if (was.one) was.one(was.closure);
  else if (was.two) was.two((void *)was.data, was.closure);
  else if (was.three) was.three(was.closure, was.data, (size_t)was.length);
  else if (was.typed) was.typed(was.data);
  else return;
  atomic_fetch_add(&destroyed, 1);
}

static void *destroy_item_thread(void *x) {
  destroy_item(x);
  return NULL;
}

static void *unref_thread(void *s) {
  gv_unref(s);
  return NULL;
}

static void elsewhere(void *(*run)(void *), void *x) {
  pthread_t t;
  if (pthread_create(&t, NULL, run, x) != 0) abort();
  pthread_join(t, NULL);
}

/* Reads every byte, so that a sanitizer or a bad address is caught in the call. */
static long sum_of(const item *x) {
  long n = 0;
  for (long i = 0; i < x->length; i++) n += x->data[i];
  return n;
}

static int take(gv_store *s, int slot, int how, item x) {
  volatile long read = sum_of(&x);
  (void)read;
  switch (how) {
    case GV_REFUSE: return 7;
    case GV_DROP: destroy_item(&x); return 7;
    case GV_ONCE: destroy_item(&x); return 0;
    case GV_ELSEWHERE: elsewhere(destroy_item_thread, &x); return 0;
    default: destroy_item(&s->items[slot]); s->items[slot] = x; return 0;
  }
}

gv_store *gv_new(void) {
  gv_store *s = calloc(1, sizeof *s);
  atomic_store(&s->refs, 1);
  return s;
}

gv_store *gv_ref(gv_store *s) {
  atomic_fetch_add(&s->refs, 1);
  return s;
}

void gv_unref(gv_store *s) {
  if (atomic_fetch_sub(&s->refs, 1) != 1) return;
  destroy_item(&s->items[0]);
  destroy_item(&s->items[1]);
  free(s);
}

void gv_unref_elsewhere(gv_store *s) { elsewhere(unref_thread, s); }

void gv_park(gv_store *s) {
  gv_store *was = parked;
  parked = s ? gv_ref(s) : NULL;
  if (was) gv_unref(was);
}

long gv_parked_sum(void) { return parked ? gv_sum(parked) : -1; }

long gv_destroyed(void) { return atomic_load(&destroyed); }

int gv_set(gv_store *s, int how, const char *type, const unsigned char *data, unsigned long length,
           void (*destroy)(void *data), void *closure) {
  if (type[0] == '\0') return 9;
  item x = {.data = data, .length = (long)length, .closure = closure, .one = destroy};
  return take(s, 0, how, x);
}

int gv_bind(gv_store *s, int how, const void *data, int n, void (*destroy)(void *)) {
  item x = {.data = data, .length = n, .closure = (void *)data, .one = destroy};
  return take(s, 0, how, x);
}

int gv_message(gv_store *s, int how, void (*destroy)(void *data, void *hint), void *data, size_t size, void *hint) {
  item x = {.data = data, .length = (long)size, .closure = hint, .two = destroy};
  return take(s, 0, how, x);
}

int gv_provide(gv_store *s, int how, void *info, const void *data, size_t size,
               void (*release)(void *info, const void *data, size_t size)) {
  item x = {.data = data, .length = (long)size, .closure = info, .three = release};
  return take(s, 0, how, x);
}

int gv_typed(gv_store *s, int how, const unsigned char *data, int n, int (*destroy)(const unsigned char *data)) {
  item x = {.data = data, .length = n, .typed = destroy};
  return take(s, 0, how, x);
}

int gv_name(gv_store *s, int how, const char *name, void (*destroy)(void *)) {
  item x = {.data = (const unsigned char *)name, .length = name ? (long)strlen(name) : 0, .closure = (void *)name, .one = destroy};
  return take(s, 0, how, x);
}

int gv_pair(gv_store *s, int how, const unsigned char *a, int na, void (*free_a)(void *),
            const unsigned char *b, int nb, void (*free_b)(void *)) {
  item x = {.data = a, .length = na, .closure = (void *)a, .one = free_a};
  item y = {.data = b, .length = nb, .closure = (void *)b, .one = free_b};
  int first = take(s, 0, how, x);
  int second = take(s, 1, how, y);
  return first ? first : second;
}

gv_store *gv_make(int how, const unsigned char *data, int n, void *closure, void (*destroy)(void *)) {
  gv_store *s = gv_new();
  item x = {.data = data, .length = n, .closure = closure, .one = destroy};
  if (take(s, 0, how, x) == 0) return s;
  gv_unref(s);
  return NULL;
}

int gv_errno(gv_store *s, int how, const unsigned char *data, int n, void (*destroy)(void *)) {
  if (gv_bind(s, how, data, n, destroy) == 0) return 0;
  errno = ENOMEM;
  return -1;
}

void gv_put(gv_store *s, const unsigned char *data, int n, void (*destroy)(void *)) {
  gv_bind(s, GV_KEEP, data, n, destroy);
}

long gv_length(gv_store *s) { return s->items[0].data ? s->items[0].length + s->items[1].length : -1; }
long gv_sum(gv_store *s) { return s->items[0].data ? sum_of(&s->items[0]) + sum_of(&s->items[1]) : -1; }
int gv_at(gv_store *s, int i) { return s->items[0].data ? s->items[0].data[i] : -1; }
int gv_int_at(gv_store *s, int i) { return ((const int *)s->items[0].data)[i]; }
double gv_double_at(gv_store *s, int i) { return ((const double *)s->items[0].data)[i]; }
long long gv_long_at(gv_store *s, int i) { return ((const long long *)s->items[0].data)[i]; }
int gv_aligned(gv_store *s) { return (uintptr_t)s->items[0].data % 16 == 0; }
