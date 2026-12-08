#include <dispatch/dispatch.h>
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <strhash.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static hash_table *cache;
static int first, second, replacement;
static void *replaced;
static unsigned callbacks;

static void record_old(void *datum) {
    replaced = datum;
    ++callbacks;
}

static int check_tables(void) {
    if (hash_create(-1)) return 1;
    hash_table *normal = hash_create(0);
    if (!normal || normal->size != 97 || !normal->buckets) return 2;
    for (int i = 0; i < normal->size; ++i)
        if (normal->buckets[i]) return 3;
    // A single byte 'b' hashes to 98, hence bucket 1 in the default table.
    hash_node *b = hash_search(normal, "b", &second, NULL);
    if (!b || normal->buckets[1] != b || b->data != &second) return 4;

    cache = hash_create(1);
    if (!cache || cache->size != 1 || !cache->buckets || cache->buckets[0]) return 5;
    if (hash_search(cache, "item", NULL, record_old) || cache->buckets[0] || callbacks) return 6;

    char name[] = "item";
    hash_node *item = hash_search(cache, name, &first, record_old);
    if (!item || cache->buckets[0] != item || item->data != &first || item->next || callbacks) return 7;
    if (item->key == name) return 8;
    name[0] = 'I';
    if (hash_search(cache, name, NULL, NULL) || hash_search(cache, "item", NULL, NULL) != &first) return 9;

    hash_node *other = hash_search(cache, "other", &second, NULL);
    if (!other || other == item || cache->buckets[0] != other || other->next != item) return 10;
    // Without a callback, a hit ignores even a non-null proposed replacement.
    if (hash_search(cache, "item", &replacement, NULL) != &first || item->data != &first) return 11;
    return 0;
}

_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "polling must not call a runtime");
enum { starting, attempting, done };
static atomic_int phase, published;
static int *main_errno_slot;

static int worker(void) {
    // Compare thread-local addresses, not the initial value of either errno.
    if (&errno == main_errno_slot) return 14;
    atomic_store(&phase, attempting);
    if (pthread_mutex_lock(&mutex)) return 15;
    if (!atomic_load(&published)) return 16;
    if (hash_search(cache, "item", &replacement, record_old) != NULL) return 17;
    if (callbacks != 1 || replaced != &first) return 18;
    if (pthread_mutex_unlock(&mutex)) return 19;
    return done;
}

int main(void) {
    int error = check_tables();
    if (error) return error;
    if (pthread_mutex_lock(&mutex)) return 12;
    main_errno_slot = &errno;
    dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
    if (!queue) return 13;
    dispatch_async(queue, ^{ atomic_store(&phase, worker()); });

    int state;
    do { state = atomic_load(&phase); } while (state == starting);
    if (state != attempting) return state;
    // Keep main inside the critical section after the worker announces its
    // lock call. A no-op lock lets the worker observe the unpublished state.
    for (int i = 0; i < 65536; ++i) {
        state = atomic_load(&phase);
        if (state != attempting) return state;
        __builtin_ia32_pause();
    }
    atomic_store(&published, 1);
    if (pthread_mutex_unlock(&mutex)) return 20;
    do { state = atomic_load(&phase); } while (state == attempting);
    if (state != done) return state;

    if (pthread_mutex_lock(&mutex)) return 21;
    if (hash_search(cache, "item", NULL, NULL) != &replacement) return 22;
    if (hash_search(cache, "other", NULL, NULL) != &second) return 23;
    if (hash_search(cache, "item", NULL, record_old) || callbacks != 2 || replaced != &replacement) return 24;
    if (hash_search(cache, "item", &first, NULL) || cache->buckets[0]->next->data) return 25;
    if (pthread_mutex_unlock(&mutex)) return 26;
    return puts("strhash mutex cache: PASS") < 0 ? 27 : 0;
}
