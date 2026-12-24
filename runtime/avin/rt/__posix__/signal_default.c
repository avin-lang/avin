/* What `signals.sysl` asks of the system about a signal beyond watching it: whether the program was
 * told to ignore it, and having it act on the program as it does on one that never heard of it.
 */

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/epoll.h>
#else
#include <sys/event.h>
#endif

/* 1 where `sig` is ignored now, else 0, a number the platform does not have included. */
int32_t avin_rt_signal_ignored(int32_t sig) {
    struct sigaction now;

    if (sigaction(sig, 0, &now) != 0) return 0;
    return (now.sa_flags & SA_SIGINFO) == 0 && now.sa_handler == SIG_IGN;
}

/* A descriptor that never becomes readable, closed in every program this one starts, or -errno. */
int32_t avin_rt_signal_silence(void) {
#ifdef __linux__
    int fd = epoll_create1(EPOLL_CLOEXEC);

    return fd < 0 ? -errno : fd;
#else
    int fd = kqueue();

    if (fd < 0) return -errno;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
#endif
}

/* Closes a descriptor `avin_rt_signal_silence` answered. */
void avin_rt_signal_silence_end(int32_t fd) {
    close(fd);
}

/* Has `sig` do to the program what the system does with it where nobody has said otherwise, on the
 * calling thread and before this returns: for most signals it never does. A signal that stops the
 * program returns once it is continued, one whose default is nothing at once, and the signal is then
 * handled again as it was. */
void avin_rt_signal_default(int32_t sig) {
    struct sigaction system;
    struct sigaction was;
    sigset_t one;
    sigset_t mask;

    memset(&system, 0, sizeof system);
    system.sa_handler = SIG_DFL;
    sigemptyset(&system.sa_mask);
    if (sigaction(sig, &system, &was) != 0) return;

    sigemptyset(&one);
    sigaddset(&one, sig);
    pthread_sigmask(SIG_UNBLOCK, &one, &mask);
    raise(sig);
    pthread_sigmask(SIG_SETMASK, &mask, 0);
    sigaction(sig, &was, 0);
}
