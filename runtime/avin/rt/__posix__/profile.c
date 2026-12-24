/* What the profile of a program built with `--profile` needs of the system (`profile.sysl`): a clock
 * cheap enough to read at every call, a write that no buffer holds back, and the interrupt signal.
 *
 * Ctrl-C ends a program, and is how an endless one is stopped, so a profiled program writes its report
 * first. A handler may call only what is safe inside one, so the one here only writes a byte to a
 * pipe; a thread of its own reads the pipe, writes the report and then ends the program by the same
 * signal, with its default action. A program that watches the interrupt itself hears of it instead,
 * and one started with it ignored keeps it ignored.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Written by the runtime: the report. */
extern void avin_rt_profile_interrupted(void);

static int avin_profile_pipe[2] = {-1, -1};

/* Nanoseconds from some fixed moment, first read before the program starts a thread. An arm64 machine's counter is read directly, which costs a
 * fraction of a call of the system's clock; `avin_profile_scale` is the nanoseconds of one tick, in
 * 2^-32 parts. */
static uint64_t avin_profile_scale = 0;

uint64_t avin_rt_profile_clock(void) {
#if defined(__aarch64__)
    uint64_t ticks;

    if (avin_profile_scale == 0) {
        uint64_t rate;

        __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(rate));
        avin_profile_scale = (uint64_t)(((unsigned __int128)1000000000u << 32) / rate);
    }
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(ticks));
    return (uint64_t)(((unsigned __int128)ticks * avin_profile_scale) >> 32);
#else
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
#endif
}

void avin_rt_profile_write(const char *p, size_t n) {
    while (n > 0) {
        ssize_t wrote = write(2, p, n);

        if (wrote < 0 && errno == EINTR) continue;
        if (wrote <= 0) return;
        p += wrote;
        n -= (size_t)wrote;
    }
}

static void avin_profile_interrupt(int sig) {
    int saved = errno;
    char byte = 1;
    ssize_t ignored = write(avin_profile_pipe[1], &byte, 1);

    (void)sig;
    (void)ignored;
    errno = saved;
}

static void *avin_profile_loop(void *unused) {
    char byte;
    sigset_t interrupt;

    (void)unused;

    for (;;) {
        ssize_t n = read(avin_profile_pipe[0], &byte, 1);

        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        break;
    }

    avin_rt_profile_interrupted();
    signal(SIGINT, SIG_DFL);
    sigemptyset(&interrupt);
    sigaddset(&interrupt, SIGINT);
    pthread_sigmask(SIG_UNBLOCK, &interrupt, 0);
    kill(getpid(), SIGINT);
    return 0;
}

/* Called once, as the program starts; where anything it needs is refused, the signal keeps its
 * default action. */
void avin_rt_profile_watch(void) {
    struct sigaction was;
    struct sigaction sa;
    sigset_t all;
    sigset_t before;
    pthread_t thread;
    int started;

    if (sigaction(SIGINT, 0, &was) != 0 || was.sa_handler != SIG_DFL) return;
    if (pipe(avin_profile_pipe) != 0) return;

    fcntl(avin_profile_pipe[0], F_SETFD, FD_CLOEXEC);
    fcntl(avin_profile_pipe[1], F_SETFD, FD_CLOEXEC);
    fcntl(avin_profile_pipe[1], F_SETFL, fcntl(avin_profile_pipe[1], F_GETFL) | O_NONBLOCK);

    /* The thread starts with every signal blocked, which it inherits from this one for a moment. */
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &before);
    started = pthread_create(&thread, 0, avin_profile_loop, 0);
    pthread_sigmask(SIG_SETMASK, &before, 0);

    if (started != 0) {
        close(avin_profile_pipe[0]);
        close(avin_profile_pipe[1]);
        return;
    }

    pthread_detach(thread);

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = avin_profile_interrupt;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, 0);
}
