/*
 * Sockets, as POSIX and Winsock both have them (design.md §5au step 2). The
 * browser host and whisker-client keep a socket in an int, as they always
 * did; on Windows a SOCKET is wider, but the values Winsock hands out are
 * small handles, and an int is what every portable program of this kind
 * keeps. Where POSIX and Winsock say a thing differently:
 *
 *   net_start()            Winsock's WSAStartup; nothing on POSIX
 *   net_close(fd)          closesocket, not close (a socket is not a file there)
 *   net_nonblock(fd, on)   O_NONBLOCK, or FIONBIO
 *   net_pending()          the last connect is under way (EINPROGRESS, or
 *                          WSAEWOULDBLOCK -- not an error)
 *   net_again()            nothing to read or room to write, yet
 *   net_sndtimeo(fd, ms)   a send that waits no longer than ms: POSIX takes
 *                          a struct timeval, Windows a DWORD of milliseconds
 *   net_poll(p, n, ms)     poll, or WSAPoll -- sockets only on Windows
 *   net_random(b, n)       n bytes from the system's secure source
 *
 * setsockopt's value is a const char * on Windows: pass (const void *).
 */
#ifndef WH_NET_H
#define WH_NET_H

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600              /* WSAPoll, inet_pton: Vista on */
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0                   /* no SIGPIPE on Windows to ask away */
#endif
typedef WSAPOLLFD net_pollfd;

static inline int net_start(void)
{
	WSADATA w;
	return WSAStartup(MAKEWORD(2, 2), &w) == 0 ? 0 : -1;
}
static inline int net_close(int fd) { return closesocket((SOCKET)fd); }
static inline int net_nonblock(int fd, int on)
{
	u_long v = on ? 1 : 0;
	return ioctlsocket((SOCKET)fd, FIONBIO, &v);
}
static inline int net_pending(void) { return WSAGetLastError() == WSAEWOULDBLOCK; }
static inline int net_again(void) { return WSAGetLastError() == WSAEWOULDBLOCK; }
static inline int net_sndtimeo(int fd, int ms)
{
	DWORD v = (DWORD)ms;
	return setsockopt((SOCKET)fd, SOL_SOCKET, SO_SNDTIMEO, (const void *)&v, sizeof v);
}
static inline int net_poll(net_pollfd *p, int n, int ms) { return WSAPoll(p, (ULONG)n, ms); }
static inline int net_random(void *b, int n)
{
	return BCryptGenRandom(NULL, (PUCHAR)b, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0 ? 0 : -1;
}
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

typedef struct pollfd net_pollfd;

static inline int net_start(void) { return 0; }
static inline int net_close(int fd) { return close(fd); }
static inline int net_nonblock(int fd, int on)
{
	int f = fcntl(fd, F_GETFL);
	return fcntl(fd, F_SETFL, on ? (f | O_NONBLOCK) : (f & ~O_NONBLOCK));
}
static inline int net_pending(void) { return errno == EINPROGRESS; }
static inline int net_again(void) { return errno == EAGAIN || errno == EWOULDBLOCK; }
static inline int net_sndtimeo(int fd, int ms)
{
	struct timeval v = { ms / 1000, (ms % 1000) * 1000 };
	return setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &v, sizeof v);
}
static inline int net_poll(net_pollfd *p, int n, int ms) { return poll(p, (nfds_t)n, ms); }
static inline int net_random(void *b, int n)
{
	FILE *u = fopen("/dev/urandom", "rb");
	int ok = u != NULL && fread(b, 1, (size_t)n, u) == (size_t)n;
	if (u != NULL) fclose(u);
	return ok ? 0 : -1;
}
#endif

#endif
