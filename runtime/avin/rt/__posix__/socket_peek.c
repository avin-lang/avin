/* Whether a read of a connected stream socket would answer without waiting.
 *
 * A select's `readable()` arm asks this of a connection before it waits, and again when the poller
 * reports the descriptor, so a server asks it at least once for every request. It peeks at one byte
 * with `recv(MSG_PEEK | MSG_DONTWAIT)`, which reads nothing and leaves the socket as it was: one system
 * call that looks at the socket's own queue. `poll` would answer the same, but on macOS it builds and
 * tears down a kernel event queue at every call, which at thousands of connections took a third of a
 * worker's time.
 */

#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>

/* 1 where a read of the stream socket `fd` would answer at once: bytes have arrived, the other end
 * has finished sending, or the socket has failed, so the read answers the failure. 0 where it would
 * wait. */
int avin_rt_socket_peek(int fd) {
    char byte;
    for (;;) {
        ssize_t n = recv(fd, &byte, 1, MSG_PEEK | MSG_DONTWAIT);
        if (n >= 0) return 1;
        if (errno == EINTR) continue;
        return errno == EAGAIN || errno == EWOULDBLOCK ? 0 : 1;
    }
}
