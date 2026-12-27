/* The directories a program is looked for in where there is no `PATH`.
 *
 * Starting a program by its bare name falls back on a list the C library holds, and the lists differ:
 * macOS's `posix_spawnp` and FreeBSD's `execvp` read `_PATH_DEFPATH`, and glibc's both read
 * `confstr(_CS_PATH)`, which on macOS answers another list. So each is asked for the one its own start
 * uses. */

#include <stddef.h>
#include <string.h>
#include <unistd.h>

#if defined(__APPLE__) || defined(__FreeBSD__)
#include <paths.h>
#endif

/* Writes the list at `into`, which has room for `room` bytes, and answers its length, or 0 where it
 * does not fit. Nothing ends it. */
size_t avin_rt_default_search_path(char *into, size_t room) {
#if defined(__APPLE__) || defined(__FreeBSD__)
    size_t len = strlen(_PATH_DEFPATH);

    if (len > room) return 0;

    memcpy(into, _PATH_DEFPATH, len);
    return len;
#else
    /* The count holds the zero byte that ends the list. */
    size_t len = confstr(_CS_PATH, into, room);

    return len == 0 || len > room ? 0 : len - 1;
#endif
}
