#ifndef NET_ACCEPT_RESET_H
#define NET_ACCEPT_RESET_H

/* Connects to 127.0.0.1:port and resets the connection at once (SO_LINGER of zero, then close), so
 * the listener holds, queued, a connection its client has already ended. Zero where it did. */
int nar_connect_and_reset(int port);

#endif
