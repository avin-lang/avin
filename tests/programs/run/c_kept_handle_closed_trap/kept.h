// A C library whose objects keep each other by a bare pointer, as FreeType's faces and Cairo's font
// faces do. Nothing is ever really freed: an object given back is marked, every later use of it is
// counted as a fault, and the order objects went back in is written to a log.
#ifndef KEPT_H
#define KEPT_H

typedef struct kh_thing kh_thing;     // no reference count
typedef struct kh_counted kh_counted; // counted: kh_counted_ref, kh_counted_unref
typedef struct kh_pool kh_pool;       // safe on any thread
typedef struct kh_holder kh_holder;   // keeps a thing, a counted, a pool and a box, by pointer
typedef struct kh_box kh_box;         // keeps a holder by pointer
typedef struct kh_owner kh_owner;     // counted, with user data; keeps a thing and a counted

kh_thing *kh_thing_new(int id);
void kh_thing_free(kh_thing *t);
int kh_thing_value(kh_thing *t);
// A thing calls its listeners when it is poked, until each is forgotten.
void kh_thing_listen(kh_thing *t, void (*listener)(void *userdata, int value), void *userdata);
void kh_thing_forget(kh_thing *t, void *userdata);

kh_counted *kh_counted_new(int id);
kh_counted *kh_counted_ref(kh_counted *c);
void kh_counted_unref(kh_counted *c);
int kh_counted_value(kh_counted *c);

kh_pool *kh_pool_new(int id);
void kh_pool_free(kh_pool *p);
int kh_pool_value(kh_pool *p);

// A holder of `t`, which may be null. Its free reads everything it keeps.
kh_holder *kh_holder_new(int id, kh_thing *t);
void kh_holder_free(kh_holder *h);
void kh_holder_set(kh_holder *h, kh_thing *t);
void kh_holder_set_counted(kh_holder *h, kh_counted *c);
void kh_holder_set_pool(kh_holder *h, kh_pool *p);
void kh_holder_set_box(kh_holder *h, kh_box *b);
// Takes the thing: the holder frees it with itself.
void kh_holder_take(kh_holder *h, kh_thing *t);
// The sum of the values of what it keeps.
int kh_holder_sum(kh_holder *h);
// Pokes the thing it keeps with `value`: how many listeners heard.
int kh_holder_poke(kh_holder *h, int value);

kh_box *kh_box_new(int id, kh_holder *h);
void kh_box_free(kh_box *b);
int kh_box_sum(kh_box *b);

typedef struct { int unused; } kh_key;
kh_owner *kh_owner_new(int id, kh_thing *t);
kh_owner *kh_owner_new_counted(int id, kh_counted *c);
kh_owner *kh_owner_ref(kh_owner *o);
void kh_owner_unref(kh_owner *o);
int kh_owner_set_user_data(kh_owner *o, const kh_key *key, void *data, void (*destroy)(void *));
int kh_owner_sum(kh_owner *o);
// C takes a reference of its own to the owner, and gives it back: on this thread, or on a thread it
// starts and waits for.
void kh_hold(kh_owner *o);
void kh_let_go(int threaded);

// The objects made, the objects given back, and the uses of an object after it was given back.
int kh_made(void);
int kh_freed(void);
int kh_faults(void);
// What went back since the log was last read, in order: a letter for the kind and the object's id.
const char *kh_log(void);

#endif
