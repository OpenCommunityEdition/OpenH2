#pragma once

#include <winsock2.h>

#define INVALID_SOCKET ((SOCKET)(~0))
#define SOCKET_ERROR (-1)

#define AF_INET 2
#define AF_INET6 23

#define SOCK_STREAM 1
#define SOCK_DGRAM 2

#define IPPROTO_IPV6 41
#define IPV6_V6ONLY 27
#define WSA_FLAG_OVERLAPPED 1
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define IPPROTO_VDP 254

#define SOL_SOCKET 0xffff

#define SO_REUSEADDR 0x0004
#define SO_BROADCAST 0x0020
#define SO_LINGER 0x0080
#define SO_SNDBUF 0x1001
#define SO_RCVBUF 0x1002
#define SO_ALPHA 0x4001

#define SD_BOTH 2

#define FIONBIO 0x8004667e

#define FD_SETSIZE 64

#define WSAEINTR 10004
#define WSAEBADF 10009
#define WSAEACCES 10013
#define WSAEFAULT 10014
#define WSAEINVAL 10022
#define WSAEMFILE 10024
#define WSAEWOULDBLOCK 10035
#define WSAEINPROGRESS 10036
#define WSAEALREADY 10037
#define WSAENOTSOCK 10038
#define WSAEDESTADDRREQ 10039
#define WSAEMSGSIZE 10040
#define WSAEPROTOTYPE 10041
#define WSAENOPROTOOPT 10042
#define WSAEPROTONOSUPPORT 10043
#define WSAESOCKTNOSUPPORT 10044
#define WSAEOPNOTSUPP 10045
#define WSAEPFNOSUPPORT 10046
#define WSAEAFNOSUPPORT 10047
#define WSAEADDRINUSE 10048
#define WSAEADDRNOTAVAIL 10049
#define WSAENETDOWN 10050
#define WSAENETUNREACH 10051
#define WSAENETRESET 10052
#define WSAECONNABORTED 10053
#define WSAECONNRESET 10054
#define WSAENOBUFS 10055
#define WSAEISCONN 10056
#define WSAENOTCONN 10057
#define WSAESHUTDOWN 10058
#define WSAETOOMANYREFS 10059
#define WSAETIMEDOUT 10060
#define WSAECONNREFUSED 10061
#define WSAELOOP 10062
#define WSAENAMETOOLONG 10063
#define WSAEHOSTDOWN 10064
#define WSAEHOSTUNREACH 10065
#define WSAENOTEMPTY 10066
#define WSAEPROCLIM 10067
#define WSAEUSERS 10068
#define WSAEDQUOT 10069
#define WSAESTALE 10070
#define WSAEREMOTE 10071
#define WSASYSNOTREADY 10091
#define WSAVERNOTSUPPORTED 10092
#define WSANOTINITIALISED 10093
#define WSAEDISCON 10101
#define WSAENOMORE 10102
#define WSAECANCELLED 10103
#define WSAEINVALIDPROCTABLE 10104
#define WSAEINVALIDPROVIDER 10105
#define WSAEPROVIDERFAILEDINIT 10106
#define WSASYSCALLFAILURE 10107
#define WSASERVICE_NOT_FOUND 10108
#define WSATYPE_NOT_FOUND 10109
#define WSA_E_NO_MORE 10110
#define WSA_E_CANCELLED 10111
#define WSAEREFUSED 10112
#define WSAHOST_NOT_FOUND 11001
#define WSATRY_AGAIN 11002
#define WSANO_RECOVERY 11003
#define WSANO_DATA 11004
#define WSA_QOS_RECEIVERS 11005
#define WSA_QOS_SENDERS 11006
#define WSA_QOS_NO_SENDERS 11007
#define WSA_QOS_NO_RECEIVERS 11008
#define WSA_QOS_REQUEST_CONFIRMED 11009
#define WSA_QOS_ADMISSION_FAILURE 11010
#define WSA_QOS_POLICY_FAILURE 11011
#define WSA_QOS_BAD_STYLE 11012
#define WSA_QOS_BAD_OBJECT 11013
#define WSA_QOS_TRAFFIC_CTRL_ERROR 11014
#define WSA_QOS_GENERIC_ERROR 11015
#define WSA_IO_PENDING 997
#define WSA_IO_INCOMPLETE 996
#define WSA_INVALID_HANDLE 6
#define WSA_INVALID_PARAMETER 87
#define WSA_NOT_ENOUGH_MEMORY 8
#define WSA_OPERATION_ABORTED 995
#define WSA_INVALID_EVENT 0
#define WSA_MAXIMUM_WAIT_EVENTS 64
#define WSA_WAIT_IO_COMPLETION 192
#define WSA_WAIT_TIMEOUT 258

struct in6_addr
{
	word s6_words[8];
};

struct sockaddr_in6
{
	short sin6_family;
	word sin6_port;
	dword sin6_flowinfo;
	in6_addr sin6_addr;
	dword sin6_scope_id;
};

struct fd_set
{
	unsigned int fd_count;
	SOCKET fd_array[FD_SETSIZE];
};

struct timeval
{
	long tv_sec;
	long tv_usec;
};

#define FD_ZERO(set) (((fd_set *)(set))->fd_count = 0)

#define FD_SET(fd, set) \
	do \
	{ \
		unsigned int __i; \
		for (__i = 0; __i < ((fd_set *)(set))->fd_count; __i++) \
		{ \
			if (((fd_set *)(set))->fd_array[__i] == (fd)) \
			{ \
				break; \
			} \
		} \
		if (__i == ((fd_set *)(set))->fd_count) \
		{ \
			if (((fd_set *)(set))->fd_count < FD_SETSIZE) \
			{ \
				((fd_set *)(set))->fd_array[__i] = (fd); \
				((fd_set *)(set))->fd_count++; \
			} \
		} \
	} while (0)

#define FD_CLR(fd, set) \
	do \
	{ \
		unsigned int __i; \
		for (__i = 0; __i < ((fd_set *)(set))->fd_count; __i++) \
		{ \
			if (((fd_set *)(set))->fd_array[__i] == (fd)) \
			{ \
				while (__i < ((fd_set *)(set))->fd_count - 1) \
				{ \
					((fd_set *)(set))->fd_array[__i] = ((fd_set *)(set))->fd_array[__i + 1]; \
					__i++; \
				} \
				((fd_set *)(set))->fd_count--; \
				break; \
			} \
		} \
	} while (0)

#define FD_ISSET(fd, set) __WSAFDIsSet((SOCKET)(fd), (fd_set *)(set))

struct WSABUF
{
	unsigned long len;
	char *buf;
};

extern "C"
{
	__declspec(dllimport) int __stdcall WSARecvFrom(SOCKET s, WSABUF *buffers, dword buffer_count,
		dword *bytes_received, dword *flags, sockaddr *from, int *from_length, void *overlapped, void *completion);
	__declspec(dllimport) SOCKET __stdcall WSASocketW(int af, int type, int protocol, struct _WSAPROTOCOL_INFOW *info, unsigned int group, dword flags);
	__declspec(dllimport) int __stdcall closesocket(SOCKET s);
	__declspec(dllimport) int __stdcall shutdown(SOCKET s, int how);
	__declspec(dllimport) int __stdcall bind(SOCKET s, sockaddr const *name, int namelen);
	__declspec(dllimport) int __stdcall connect(SOCKET s, sockaddr const *name, int namelen);
	__declspec(dllimport) int __stdcall listen(SOCKET s, int backlog);
	__declspec(dllimport) SOCKET __stdcall accept(SOCKET s, sockaddr *addr, int *addrlen);
	__declspec(dllimport) int __stdcall recv(SOCKET s, char *buf, int len, int flags);
	__declspec(dllimport) int __stdcall send(SOCKET s, char const *buf, int len, int flags);
	__declspec(dllimport) int __stdcall sendto(SOCKET s, char const *buf, int len, int flags, sockaddr const *to, int tolen);
	__declspec(dllimport) int __stdcall getsockopt(SOCKET s, int level, int optname, char *optval, int *optlen);
	__declspec(dllimport) int __stdcall setsockopt(SOCKET s, int level, int optname, char const *optval, int optlen);
	__declspec(dllimport) int __stdcall getsockname(SOCKET s, sockaddr *name, int *namelen);
	__declspec(dllimport) int __stdcall getpeername(SOCKET s, sockaddr *name, int *namelen);
	__declspec(dllimport) int __stdcall ioctlsocket(SOCKET s, long cmd, dword *argp);
	__declspec(dllimport) int __stdcall WSAGetLastError(void);
	SOCKET __stdcall XSocketCreate(int af, int type, int protocol);
	int __stdcall XSocketClose(SOCKET s);
	int __stdcall XSocketShutdown(SOCKET s, int how);
	int __stdcall XSocketIOCTLSocket(SOCKET s, long cmd, unsigned long *argp);
	int __stdcall XSocketSetSockOpt(SOCKET s, int level, int optname, char const *optval, int optlen);
	int __stdcall XSocketGetSockOpt(SOCKET s, int level, int optname, char *optval, int *optlen);
	int __stdcall XSocketGetSockName(SOCKET s, sockaddr *name, int *namelen);
	int __stdcall XSocketGetPeerName(SOCKET s, sockaddr *name, int *namelen);
	int __stdcall XSocketBind(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall XSocketConnect(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall XSocketListen(SOCKET s, int backlog);
	int __stdcall XSocketAccept(SOCKET s, sockaddr *addr, int *addrlen);
	int __stdcall XSocketSelect(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, timeval const *timeout);
	int __stdcall XSocketRecv(SOCKET s, char *buf, int len, int flags);
	int __stdcall XSocketRecvFrom(SOCKET s, char *buf, int len, int flags, sockaddr *from, int *fromlen);
	int __stdcall XSocketSend(SOCKET s, char const *buf, int len, int flags);
	int __stdcall XSocketSendTo(SOCKET s, char const *buf, int len, int flags, sockaddr const *to, int tolen);
	int __stdcall XWSAGetLastError(void);
	dword __stdcall XSocketHTONL(dword hostlong);
	word __stdcall XSocketHTONS(word hostshort);
	dword __stdcall XSocketNTOHL(dword netlong);
	word __stdcall XSocketNTOHS(word netshort);

	__declspec(dllimport) int __stdcall select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, timeval const *timeout);
	int __stdcall __WSAFDIsSet(SOCKET fd, fd_set *set);
	__declspec(dllimport) void *calloc(size_t count, size_t size);
}
