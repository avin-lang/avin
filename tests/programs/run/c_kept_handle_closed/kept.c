#include "kept.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct kh_listener { void (*call)(void *, int); void *userdata; };
struct kh_thing { int id; int freed; struct kh_listener listeners[4]; int listening; };
struct kh_counted { int id; int freed; int refs; };
struct kh_pool { int id; int freed; };
struct kh_holder { int id; int freed; kh_thing *thing; kh_counted *counted; kh_pool *pool; kh_box *box; kh_thing *taken; };
struct kh_box { int id; int freed; kh_holder *holder; };
struct kh_owner { int id; int freed; int refs; kh_thing *thing; kh_counted *counted; void *data; void (*destroy)(void *); };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int made, freed, faults;
static char written[1 << 16];
static char answered[1 << 16];

static void *fresh(size_t size) {
    void *p = calloc(1, size);
    if (!p) abort();
    pthread_mutex_lock(&lock);
    made++;
    pthread_mutex_unlock(&lock);
    return p;
}

static void fault(void) {
    pthread_mutex_lock(&lock);
    faults++;
    pthread_mutex_unlock(&lock);
}

// Marks an object given back and writes it to the log; an object given back twice is a fault.
static void gone(int *flag, char kind, int id) {
    pthread_mutex_lock(&lock);
    if (*flag) faults++;
    else {
        *flag = 1;
        freed++;
        size_t n = strlen(written);
        if (n + 16 < sizeof written) snprintf(written + n, sizeof written - n, "%s%c%d", n ? " " : "", kind, id);
    }
    pthread_mutex_unlock(&lock);
}

kh_thing *kh_thing_new(int id) { kh_thing *t = fresh(sizeof *t); t->id = id; return t; }
void kh_thing_free(kh_thing *t) {
    // A thing still listened to when it goes back was not told to forget.
    if (t->listening) fault();
    gone(&t->freed, 't', t->id);
}
int kh_thing_value(kh_thing *t) { if (t->freed) { fault(); return 0; } return t->id; }
void kh_thing_listen(kh_thing *t, void (*listener)(void *, int), void *userdata) {
    if (t->freed || t->listening == 4) { fault(); return; }
    t->listeners[t->listening].call = listener;
    t->listeners[t->listening].userdata = userdata;
    t->listening++;
}
void kh_thing_forget(kh_thing *t, void *userdata) {
    if (t->freed) { fault(); return; }
    for (int i = 0; i < t->listening; i++) {
        if (t->listeners[i].userdata != userdata) continue;
        t->listeners[i] = t->listeners[--t->listening];
        return;
    }
    fault();
}

kh_counted *kh_counted_new(int id) { kh_counted *c = fresh(sizeof *c); c->id = id; c->refs = 1; return c; }
kh_counted *kh_counted_ref(kh_counted *c) { if (c->freed) fault(); else c->refs++; return c; }
void kh_counted_unref(kh_counted *c) { if (c->freed) fault(); else if (--c->refs == 0) gone(&c->freed, 'c', c->id); }
int kh_counted_value(kh_counted *c) { if (c->freed) { fault(); return 0; } return c->id; }

kh_pool *kh_pool_new(int id) { kh_pool *p = fresh(sizeof *p); p->id = id; return p; }
void kh_pool_free(kh_pool *p) { gone(&p->freed, 'p', p->id); }
int kh_pool_value(kh_pool *p) { if (p->freed) { fault(); return 0; } return p->id; }

kh_holder *kh_holder_new(int id, kh_thing *t) { kh_holder *h = fresh(sizeof *h); h->id = id; h->thing = t; return h; }
void kh_holder_set(kh_holder *h, kh_thing *t) { if (h->freed) fault(); h->thing = t; }
void kh_holder_set_counted(kh_holder *h, kh_counted *c) { if (h->freed) fault(); h->counted = c; }
void kh_holder_set_pool(kh_holder *h, kh_pool *p) { if (h->freed) fault(); h->pool = p; }
void kh_holder_set_box(kh_holder *h, kh_box *b) { if (h->freed) fault(); h->box = b; }
void kh_holder_take(kh_holder *h, kh_thing *t) { if (h->freed || t->freed) fault(); h->taken = t; }
int kh_holder_sum(kh_holder *h) {
    if (h->freed) { fault(); return 0; }
    int sum = 0;
    if (h->thing) sum += kh_thing_value(h->thing);
    if (h->counted) sum += kh_counted_value(h->counted);
    if (h->pool) sum += kh_pool_value(h->pool);
    if (h->taken) sum += kh_thing_value(h->taken);
    return sum;
}
int kh_holder_poke(kh_holder *h, int value) {
    if (h->freed || !h->thing || h->thing->freed) { fault(); return 0; }
    int heard = h->thing->listening;
    for (int i = 0; i < heard; i++) h->thing->listeners[i].call(h->thing->listeners[i].userdata, value);
    return heard;
}
void kh_holder_free(kh_holder *h) {
    // The holder's last look at what it keeps: a fault where any of it went back first.
    if (!h->freed) (void)kh_holder_sum(h);
    gone(&h->freed, 'h', h->id);
    if (h->taken) kh_thing_free(h->taken);
}

kh_box *kh_box_new(int id, kh_holder *h) { kh_box *b = fresh(sizeof *b); b->id = id; b->holder = h; return b; }
int kh_box_sum(kh_box *b) { if (b->freed) { fault(); return 0; } return kh_holder_sum(b->holder); }
void kh_box_free(kh_box *b) { gone(&b->freed, 'b', b->id); }

kh_owner *kh_owner_new(int id, kh_thing *t) { kh_owner *o = fresh(sizeof *o); o->id = id; o->refs = 1; o->thing = t; return o; }
kh_owner *kh_owner_new_counted(int id, kh_counted *c) { kh_owner *o = fresh(sizeof *o); o->id = id; o->refs = 1; o->counted = c; return o; }
kh_owner *kh_owner_ref(kh_owner *o) {
    pthread_mutex_lock(&lock);
    o->refs++;
    pthread_mutex_unlock(&lock);
    return o;
}
int kh_owner_sum(kh_owner *o) {
    if (o->freed) { fault(); return 0; }
    int sum = 0;
    if (o->thing) sum += kh_thing_value(o->thing);
    if (o->counted) sum += kh_counted_value(o->counted);
    return sum;
}
void kh_owner_unref(kh_owner *o) {
    pthread_mutex_lock(&lock);
    int left = --o->refs;
    pthread_mutex_unlock(&lock);
    if (left != 0) return;
    // The owner's last look at what it keeps, and then its user data is destroyed.
    (void)kh_owner_sum(o);
    gone(&o->freed, 'o', o->id);
    if (o->destroy) o->destroy(o->data);
}
int kh_owner_set_user_data(kh_owner *o, const kh_key *key, void *data, void (*destroy)(void *)) {
    (void)key;
    if (o->freed) { fault(); return 1; }
    if (o->destroy) o->destroy(o->data);
    o->data = data;
    o->destroy = destroy;
    return 0;
}

static kh_owner *held;
void kh_hold(kh_owner *o) { held = kh_owner_ref(o); }
static void *let_go(void *unused) {
    (void)unused;
    kh_owner_unref(held);
    held = 0;
    return 0;
}
void kh_let_go(int threaded) {
    if (!threaded) { (void)let_go(0); return; }
    pthread_t thread;
    if (pthread_create(&thread, 0, let_go, 0) != 0) abort();
    pthread_join(thread, 0);
}

int kh_made(void) { pthread_mutex_lock(&lock); int n = made; pthread_mutex_unlock(&lock); return n; }
int kh_freed(void) { pthread_mutex_lock(&lock); int n = freed; pthread_mutex_unlock(&lock); return n; }
int kh_faults(void) { pthread_mutex_lock(&lock); int n = faults; pthread_mutex_unlock(&lock); return n; }
const char *kh_log(void) {
    pthread_mutex_lock(&lock);
    strcpy(answered, written);
    written[0] = 0;
    pthread_mutex_unlock(&lock);
    return answered;
}
