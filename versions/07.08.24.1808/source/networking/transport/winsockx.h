#ifndef __WINSOCKX_H__
#define __WINSOCKX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifndef _XBOX

#include <winsock2.h>
#include <ws2tcpip.h>

/* ---------- constants */

/* an option that only the Xbox knows */
#define SO_ALPHA 0x4001

/* the protocol of xlive.dll with voice behind the encrypted data */
#define IPPROTO_VDP 254

/* The part of xlive.dll (Games for Windows - LIVE) that has to do with the network. The game imports it by number, so the order of the
declarations is that of the numbers and the names are those of the public documentation. XSocket... are the sockets of the secure network. */

#define XNET_STARTUP_BYPASS_SECURITY 0x01

#define XNET_ETHERNET_LINK_ACTIVE 0x01
#define XNET_ETHERNET_LINK_100MBPS 0x02
#define XNET_ETHERNET_LINK_10MBPS 0x04
#define XNET_ETHERNET_LINK_FULL_DUPLEX 0x08
#define XNET_ETHERNET_LINK_HALF_DUPLEX 0x10

#define XNET_GET_XNADDR_PENDING 0x00000000
#define XNET_GET_XNADDR_NONE 0x00000001
#define XNET_GET_XNADDR_ETHERNET 0x00000002
#define XNET_GET_XNADDR_STATIC 0x00000004
#define XNET_GET_XNADDR_DHCP 0x00000008
#define XNET_GET_XNADDR_PPPOE 0x00000010
#define XNET_GET_XNADDR_GATEWAY 0x00000020
#define XNET_GET_XNADDR_DNS 0x00000040
#define XNET_GET_XNADDR_ONLINE 0x00000080

#define XNET_CONNECT_STATUS_IDLE 0x00000000
#define XNET_CONNECT_STATUS_PENDING 0x00000001
#define XNET_CONNECT_STATUS_CONNECTED 0x00000002
#define XNET_CONNECT_STATUS_LOST 0x00000003

#define XNET_XNKID_MASK 0xF0
#define XNET_XNKID_SYSTEM_LINK 0x00
#define XNET_XNKID_ONLINE_PEER 0x80

#define XNET_QOS_LISTEN_ENABLE 0x01
#define XNET_QOS_LISTEN_DISABLE 0x02
#define XNET_QOS_LISTEN_SET_DATA 0x04
#define XNET_QOS_LISTEN_SET_BITSPERSEC 0x08
#define XNET_QOS_LISTEN_RELEASE 0x10

#define XNET_XNQOSINFO_COMPLETE 0x01
#define XNET_XNQOSINFO_TARGET_CONTACTED 0x02
#define XNET_XNQOSINFO_TARGET_DISABLED 0x04
#define XNET_XNQOSINFO_DATA_RECEIVED 0x08
#define XNET_XNQOSINFO_PARTIAL_COMPLETE 0x10

#define XLIVE_INITFLAG_USE_ADAPTER_NAME 0x00000001

struct XNetStartupParams
{
	byte cfgSizeOfStruct;
	byte cfgFlags;
	byte cfgSockMaxDgramSockets;
	byte cfgSockMaxStreamSockets;
	byte cfgSockDefaultRecvBufsizeInK;
	byte cfgSockDefaultSendBufsizeInK;
	byte cfgKeyRegMax;
	byte cfgSecRegMax;
	byte cfgQosDataLimitDiv4;
	byte cfgQosProbeTimeoutInSeconds;
	byte cfgQosProbeRetries;
	byte cfgQosSrvMaxSimultaneousResponses;
	byte cfgQosPairWaitTimeInSeconds;
};

#pragma pack(push, 1)

struct XNADDR
{
	in_addr ina;
	in_addr inaOnline;
	word wPortOnline;
	byte abEnet[6];
	byte abOnline[20];
};

struct XNKID
{
	byte ab[8];
};

struct XNKEY
{
	byte ab[16];
};

#pragma pack(pop)

struct XNQOSINFO
{
	byte bFlags;
	byte bReserved;
	word cProbesXmit;
	word cProbesRecv;
	word cbData;
	byte *pbData;
	word wRttMinInMsecs;
	word wRttMedInMsecs;
	dword dwUpBitsPerSec;
	dword dwDnBitsPerSec;
};

struct XNQOS
{
	unsigned int cxnqos;
	unsigned int cxnqosPending;
	XNQOSINFO axnqosinfo[1];
};

struct XLIVE_INITIALIZE_INFO
{
	unsigned int cbSize;
	dword dwFlags;
	struct IUnknown *pD3D;
	void *pD3DPP;
	word langID;
	word wReserved1;
	char const *pszAdapterName;
	word wLivePortOverride;
	word wReserved2;
};

extern "C"
{
	int __stdcall XWSAStartup(word wVersionRequested, WSAData *lpWSAData); /* 1 */
	int __stdcall XWSACleanup(void);
	SOCKET __stdcall XSocketCreate(int af, int type, int protocol);
	int __stdcall XSocketClose(SOCKET s);
	int __stdcall XSocketShutdown(SOCKET s, int how);
	int __stdcall XSocketIOCTLSocket(SOCKET s, long cmd, unsigned long *argp);
	int __stdcall XSocketSetSockOpt(SOCKET s, int level, int optname, char const *optval, int optlen);
	int __stdcall XSocketGetSockOpt(SOCKET s, int level, int optname, char *optval, int *optlen);
	int __stdcall XSocketGetSockName(SOCKET s, sockaddr *name, int *namelen);
	int __stdcall XSocketGetPeerName(SOCKET s, sockaddr *name, int *namelen); /* 10 */
	int __stdcall XSocketBind(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall XSocketConnect(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall XSocketListen(SOCKET s, int backlog);
	SOCKET __stdcall XSocketAccept(SOCKET s, sockaddr *addr, int *addrlen);
	int __stdcall XSocketSelect(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, timeval const *timeout);
	int __stdcall XSocketRecv(SOCKET s, char *buf, int len, int flags); /* 18 */
	int __stdcall XSocketRecvFrom(SOCKET s, char *buf, int len, int flags, sockaddr *from, int *fromlen); /* 20 */
	int __stdcall XSocketSend(SOCKET s, char const *buf, int len, int flags); /* 22 */
	int __stdcall XSocketSendTo(SOCKET s, char const *buf, int len, int flags, sockaddr const *to, int tolen); /* 24 */
	int __stdcall XWSAGetLastError(void); /* 27 */
	dword __stdcall XSocketHTONL(dword hostlong); /* 37 */
	word __stdcall XSocketHTONS(word hostshort);
	dword __stdcall XSocketNTOHL(dword netlong);
	word __stdcall XSocketNTOHS(word netshort);

	int __stdcall XNetStartup(XNetStartupParams const *pxnsp); /* 51 */
	int __stdcall XNetCleanup(void);
	int __stdcall XNetRandom(byte *pb, unsigned int cb);
	int __stdcall XNetCreateKey(XNKID *pxnkid, XNKEY *pxnkey);
	int __stdcall XNetRegisterKey(XNKID const *pxnkid, XNKEY const *pxnkey);
	int __stdcall XNetUnregisterKey(XNKID const *pxnkid);
	int __stdcall XNetXnAddrToInAddr(XNADDR const *pxna, XNKID const *pxnkid, in_addr *pina);
	int __stdcall XNetInAddrToXnAddr(in_addr const ina, XNADDR *pxna, XNKID *pxnkid); /* 60 */
	int __stdcall XNetUnregisterInAddr(in_addr const ina); /* 63 */
	int __stdcall XNetConnect(in_addr const ina); /* 65 */
	dword __stdcall XNetGetConnectStatus(in_addr const ina);
	int __stdcall XNetQosListen(XNKID const *pxnkid, byte const *pb, unsigned int cb, dword dwBitsPerSec, dword dwFlags); /* 69 */
	int __stdcall XNetQosLookup(unsigned int cxna, XNADDR const *apxna[], XNKID const *apxnkid[], XNKEY const *apxnkey[], unsigned int cina, in_addr const aina[], dword const adwServiceId[], unsigned int cProbes, dword dwBitsPerSec, dword dwFlags, void *hEvent, XNQOS **ppxnqos);
	int __stdcall XNetQosServiceLookup(dword dwFlags, void *hEvent, XNQOS **ppxnqos);
	int __stdcall XNetQosRelease(XNQOS *pxnqos);
	dword __stdcall XNetGetTitleXnAddr(XNADDR *pxna);
	dword __stdcall XNetGetEthernetLinkStatus(void); /* 75 */
	dword __stdcall XNetSetSystemLinkPort(word wSystemLinkPort); /* 84 */

	long __stdcall XLiveInitialize(XLIVE_INITIALIZE_INFO *pPii); /* 5000 */
	void __stdcall XLiveUninitialize(void); /* 5003 */
	dword __stdcall XOnlineStartup(void); /* 5310 */
}

#else

/* the part of the Xbox SDK's network library that the game uses */

/* ---------- constants */

#define ERROR_SUCCESS 0

#define INVALID_SOCKET ((unsigned int)(~0))
#define SOCKET_ERROR (-1)

#define AF_INET 2
#define AF_INET6 23

#define SOCK_STREAM 1
#define SOCK_DGRAM 2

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

#define XNET_STARTUP_BYPASS_SECURITY 0x01

#define XNET_ETHERNET_LINK_ACTIVE 0x01
#define XNET_ETHERNET_LINK_100MBPS 0x02
#define XNET_ETHERNET_LINK_10MBPS 0x04
#define XNET_ETHERNET_LINK_FULL_DUPLEX 0x08
#define XNET_ETHERNET_LINK_HALF_DUPLEX 0x10

#define XNET_BROADCAST_VERSION_OLDER 0x00000001
#define XNET_BROADCAST_VERSION_NEWER 0x00000002

#define XNET_GET_XNADDR_PENDING 0x00000000
#define XNET_GET_XNADDR_NONE 0x00000001
#define XNET_GET_XNADDR_STATIC 0x00000004
#define XNET_GET_XNADDR_DHCP 0x00000008
#define XNET_GET_XNADDR_PPPOE 0x00000010

#define XNET_CONNECT_STATUS_IDLE 0x00000000
#define XNET_CONNECT_STATUS_PENDING 0x00000001
#define XNET_CONNECT_STATUS_CONNECTED 0x00000002
#define XNET_CONNECT_STATUS_LOST 0x00000003

#define XNET_XNKID_MASK 0xF0
#define XNET_XNKID_SYSTEM_LINK 0x00
#define XNET_XNKID_ONLINE_PEER 0x80

#define XNET_QOS_STATUS_COMPLETE 0x01
#define XNET_QOS_STATUS_TARGET_CONTACTED 0x02
#define XNET_QOS_STATUS_TARGET_DISABLED 0x04
#define XNET_QOS_STATUS_DATA_RECEIVED 0x08
#define XNET_QOS_STATUS_PARTIAL_COMPLETE 0x10

#define XNET_QOS_LISTEN_ENABLE 0x01
#define XNET_QOS_LISTEN_SET_DATA 0x04
#define XNET_QOS_LISTEN_SET_BPS 0x08
#define XNET_QOS_LISTEN_RELEASE 0x10

/* ---------- macros */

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

#define FD_ISSET(fd, set) __WSAFDIsSet((unsigned int)(fd), (fd_set *)(set))

/* ---------- types */

typedef unsigned int SOCKET;

struct in_addr
{
	union
	{
		struct
		{
			byte s_b1;
			byte s_b2;
			byte s_b3;
			byte s_b4;
		} S_un_b;
		struct
		{
			word s_w1;
			word s_w2;
		} S_un_w;
		dword S_addr;
	} S_un;
};

struct in6_addr
{
	word s6_words[8];
};

struct sockaddr
{
	word sa_family;
	char sa_data[14];
};

struct sockaddr_in
{
	short sin_family;
	word sin_port;
	in_addr sin_addr;
	char sin_zero[8];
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

struct WSAData
{
	word wVersion;
	word wHighVersion;
	char szDescription[257];
	char szSystemStatus[129];
	word iMaxSockets;
	word iMaxUdpDg;
	char *lpVendorInfo;
};

struct XNetStartupParams
{
	byte cfgSizeOfStruct;
	byte cfgFlags;
	byte cfgPrivatePoolSizeInPages;
	byte cfgEnetReceiveQueueLength;
	byte cfgIpFragMaxSimultaneous;
	byte cfgIpFragMaxPacketDiv4;
	byte cfgSockMaxSockets;
	byte cfgSockDefaultRecvBufsizeInK;
	byte cfgSockDefaultSendBufsizeInK;
	byte cfgKeyRegMax;
	byte cfgSecRegMax;
	byte cfgQosDataLimitDiv4;
};

#pragma pack(push, 1)

struct XNADDR
{
	in_addr ina;
	in_addr inaOnline;
	word wPortOnline;
	byte abEnet[6];
	byte abOnline[20];
};

struct XNKID
{
	byte ab[8];
};

struct XNKEY
{
	byte ab[16];
};

#pragma pack(pop)

struct XNQOSINFO
{
	byte bFlags;
	byte bReserved;
	word cProbesXmit;
	word cProbesRecv;
	word cbData;
	byte *pbData;
	word wRttMinInMsecs;
	word wRttMedInMsecs;
	dword dwUpBitsPerSec;
	dword dwDnBitsPerSec;
};

struct XNQOS
{
	unsigned int cxnqos;
	unsigned int cxnqosPending;
	XNQOSINFO axnqosinfo[1];
};

/* ---------- prototypes */

extern "C"
{
	SOCKET __stdcall socket(int af, int type, int protocol);
	int __stdcall closesocket(SOCKET s);
	int __stdcall shutdown(SOCKET s, int how);
	int __stdcall bind(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall connect(SOCKET s, sockaddr const *name, int namelen);
	int __stdcall listen(SOCKET s, int backlog);
	SOCKET __stdcall accept(SOCKET s, sockaddr *addr, int *addrlen);
	int __stdcall recv(SOCKET s, char *buf, int len, int flags);
	int __stdcall send(SOCKET s, char const *buf, int len, int flags);
	int __stdcall recvfrom(SOCKET s, char *buf, int len, int flags, sockaddr *from, int *fromlen);
	int __stdcall sendto(SOCKET s, char const *buf, int len, int flags, sockaddr const *to, int tolen);
	int __stdcall getsockopt(SOCKET s, int level, int optname, char *optval, int *optlen);
	int __stdcall setsockopt(SOCKET s, int level, int optname, char const *optval, int optlen);
	int __stdcall getsockname(SOCKET s, sockaddr *name, int *namelen);
	int __stdcall getpeername(SOCKET s, sockaddr *name, int *namelen);
	int __stdcall ioctlsocket(SOCKET s, long cmd, dword *argp);
	int __stdcall select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, timeval const *timeout);
	int __stdcall __WSAFDIsSet(SOCKET fd, fd_set *set);
	dword __stdcall ntohl(dword netlong);
	word __stdcall ntohs(word netshort);
	word __stdcall htons(word hostshort);
	dword __stdcall inet_addr(char const *cp);
	int __stdcall WSAGetLastError(void);
	int __stdcall WSAStartup(word wVersionRequested, WSAData *lpWSAData);
	int __stdcall WSACleanup(void);

	int __stdcall XNetStartup(XNetStartupParams const *pxnsp);
	int __stdcall XNetCleanup(void);
	int __stdcall XNetRandom(byte *pb, unsigned int cb);
	int __stdcall XNetCreateKey(XNKID *pxnkid, XNKEY *pxnkey);
	int __stdcall XNetRegisterKey(XNKID const *pxnkid, XNKEY const *pxnkey);
	int __stdcall XNetUnregisterKey(XNKID const *pxnkid);
	int __stdcall XNetXnAddrToInAddr(XNADDR const *pxna, XNKID const *pxnkid, in_addr *pina);
	int __stdcall XNetInAddrToXnAddr(in_addr const ina, XNADDR *pxna, XNKID *pxnkid);
	int __stdcall XNetUnregisterInAddr(in_addr const ina);
	int __stdcall XNetConnect(in_addr const ina);
	dword __stdcall XNetGetConnectStatus(in_addr const ina);
	dword __stdcall XNetGetTitleXnAddr(XNADDR *pxna);
	dword __stdcall XNetGetEthernetLinkStatus(void);
	dword __stdcall XNetGetBroadcastVersionStatus(int fReset);
	int __stdcall XNetQosListen(XNKID const *pxnkid, byte const *pb, unsigned int cb, dword dwBitsPerSec, dword dwFlags);
	int __stdcall XNetQosLookup(unsigned int cxna, XNADDR const *apxna[], XNKID const *apxnkid[], XNKEY const *apxnkey[], unsigned int cina, in_addr const aina[], dword const adwServiceId[], unsigned int cProbes, dword dwBitsPerSec, dword dwFlags, void *hEvent, XNQOS **ppxnqos);
	int __stdcall XNetQosServiceLookup(dword dwFlags, void *hEvent, XNQOS **ppxnqos);
	int __stdcall XNetQosRelease(XNQOS *pxnqos);
}

#endif // _XBOX

#endif // __WINSOCKX_H__
