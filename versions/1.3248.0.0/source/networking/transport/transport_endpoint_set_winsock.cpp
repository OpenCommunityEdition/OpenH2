#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "networking/network_event.h"
#include "networking/transport/transport_endpoint_set_winsock.h"
#include "networking/transport/transport_endpoint_winsock.h"
#include "transport_winsock.h"

#include <stdlib.h>

#undef memcpy
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\transport\\transport_endpoint_set_winsock.cpp"

/* ---------- types */

struct transport_endpoint_set
{
	fd_set read_fds;
	transport_endpoint **endpoint_array;
	short array_size;
	short max_index;
	short current_index;
	bool changed;
};

/* ---------- prototypes */

static short get_next_available_set_array_index(transport_endpoint_set *set);
static int __cdecl poll_endpoint_array_compare_proc(void const *a, void const *b);

/* ---------- public code */

transport_endpoint_set *transport_endpoint_set_create(short maximum_endpoints)
{
	match_assert(THIS_FILE, 46, maximum_endpoints>0);
	match_assert(THIS_FILE, 47, maximum_endpoints<=FD_SETSIZE);

	transport_endpoint_set *new_set = (transport_endpoint_set *)match_malloc(THIS_FILE, 49, sizeof(transport_endpoint_set));
	if (new_set != NULL)
	{
		if (maximum_endpoints <= FD_SETSIZE)
		{
			new_set->changed = false;
			FD_ZERO(&new_set->read_fds);
			new_set->endpoint_array = (transport_endpoint **)calloc(maximum_endpoints, sizeof(transport_endpoint *));
			if (new_set->endpoint_array != NULL)
			{
				new_set->array_size = maximum_endpoints;
				new_set->max_index = NONE;
				new_set->current_index = 0;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: OUT OF MEMORY - transport_endpoint_set_create failed"));
				match_free(THIS_FILE, 65, new_set);
				new_set = NULL;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: OUT OF MEMORY - transport_endpoint_set_create failed"));
			match_free(THIS_FILE, 72, new_set);
			new_set = NULL;
		}
	}

	return new_set;
}

void transport_endpoint_set_delete(transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 83, set!=NULL);
	match_assert(THIS_FILE, 84, set->endpoint_array!=NULL);

	match_free(THIS_FILE, 86, set->endpoint_array);
	match_free(THIS_FILE, 87, set);
}

bool transport_endpoint_set_poll(transport_endpoint_set *set, unsigned short milliseconds_timeout)
{
	bool success = true;

	match_assert(THIS_FILE, 101, set!=NULL);

	timeval timeout;
	timeout.tv_sec = 0;
	timeout.tv_usec = 1000 * milliseconds_timeout;

	long i;
	if (set->changed)
	{
		qsort(set->endpoint_array, set->max_index + 1, sizeof(transport_endpoint *), poll_endpoint_array_compare_proc);

		/* an original bug: when every endpoint was removed, this reads in front of the array */
		while (set->endpoint_array[set->max_index] == NULL)
		{
			set->max_index--;
		}

		FD_ZERO(&set->read_fds);
		for (i = 0; i <= set->max_index; i++)
		{
			FD_SET(set->endpoint_array[i]->socket, &set->read_fds);
			SET_BIT(set->endpoint_array[i]->flags, _endpoint_readable, false);
		}

		set->changed = false;
	}
	else
	{
		for (i = 0; i <= set->max_index; i++)
		{
			SET_BIT(set->endpoint_array[i]->flags, _endpoint_readable, false);
		}
	}

	fd_set test_fds;
	memcpy(&test_fds, &set->read_fds, sizeof(fd_set));

	i = select(set->max_index + 1, &test_fds, NULL, NULL, &timeout);
	if (i > 0)
	{
		for (i = 0; i <= set->max_index; i++)
		{
			if (FD_ISSET(set->endpoint_array[i]->socket, &test_fds))
			{
				SET_BIT(set->endpoint_array[i]->flags, _endpoint_readable, true);
			}
		}
	}
	else if (i == SOCKET_ERROR)
	{
		NETWORK_EVENT(_network_event_level_error, ("transport:endpoint: transport_endpoint_set_poll failed: select()"));
		success = false;
	}

	return success;
}

bool transport_endpoint_set_add_endpoint(transport_endpoint_set *set, transport_endpoint *endpoint)
{
	match_assert(THIS_FILE, 170, set!=NULL);
	match_assert(THIS_FILE, 171, endpoint!=NULL);

	short index = get_next_available_set_array_index(set);
	bool success;
	if (index >= 0)
	{
		set->endpoint_array[index] = endpoint;
		FD_SET(set->endpoint_array[index]->socket, &set->read_fds);
		SET_BIT(endpoint->flags, _endpoint_in_set, true);
		set->max_index++;
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}

bool transport_endpoint_set_remove_endpoint(transport_endpoint_set *set, transport_endpoint *endpoint)
{
	short i;
	bool success = false;

	match_assert(THIS_FILE, 199, set!=NULL);
	match_assert(THIS_FILE, 200, endpoint!=NULL);

	for (i = 0; i <= set->max_index; i++)
	{
		if (set->endpoint_array[i] == endpoint)
		{
			FD_CLR(endpoint->socket, &set->read_fds);
			SET_BIT(endpoint->flags, _endpoint_in_set, false);
			set->endpoint_array[i] = NULL;
			set->changed = true;
			success = true;
			break;
		}
	}

	return success;
}

void transport_endpoint_set_rewind(transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 222, set!=NULL);

	set->current_index = 0;
}

transport_endpoint *transport_endpoint_set_get_next_endpoint(transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 234, set!=NULL);

	transport_endpoint *endpoint;
	if (set->current_index <= set->max_index)
	{
		endpoint = set->endpoint_array[set->current_index];
		set->current_index++;
	}
	else
	{
		endpoint = NULL;
	}

	return endpoint;
}

short transport_endpoint_set_count_endpoints(transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 252, set!=NULL);

	return set->max_index + 1;
}

char const *winsock_error_to_string(int err)
{
	static char errbuf[256];
	char const *error_string = "";

	error_string = csnzprintf(errbuf, sizeof(errbuf), "<unknown winsock error %d>", err);

	switch (err)
	{
	case WSAEINTR:
		error_string = "WSAEINTR";
		break;
	case WSAEBADF:
		error_string = "WSAEBADF";
		break;
	case WSAEACCES:
		error_string = "WSAEACCES";
		break;
	case WSAEFAULT:
		error_string = "WSAEFAULT";
		break;
	case WSAEINVAL:
		error_string = "WSAEINVAL";
		break;
	case WSAEMFILE:
		error_string = "WSAEMFILE";
		break;
	case WSAEWOULDBLOCK:
		error_string = "WSAEWOULDBLOCK";
		break;
	case WSAEINPROGRESS:
		error_string = "WSAEINPROGRESS";
		break;
	case WSAEALREADY:
		error_string = "WSAEALREADY";
		break;
	case WSAENOTSOCK:
		error_string = "WSAENOTSOCK";
		break;
	case WSAEDESTADDRREQ:
		error_string = "WSAEDESTADDRREQ";
		break;
	case WSAEMSGSIZE:
		error_string = "WSAEMSGSIZE";
		break;
	case WSAEPROTOTYPE:
		error_string = "WSAEPROTOTYPE";
		break;
	case WSAENOPROTOOPT:
		error_string = "WSAENOPROTOOPT";
		break;
	case WSAEPROTONOSUPPORT:
		error_string = "WSAEPROTONOSUPPORT";
		break;
	case WSAESOCKTNOSUPPORT:
		error_string = "WSAESOCKTNOSUPPORT";
		break;
	case WSAEOPNOTSUPP:
		error_string = "WSAEOPNOTSUPP";
		break;
	case WSAEPFNOSUPPORT:
		error_string = "WSAEPFNOSUPPORT";
		break;
	case WSAEAFNOSUPPORT:
		error_string = "WSAEAFNOSUPPORT";
		break;
	case WSAEADDRINUSE:
		error_string = "WSAEADDRINUSE";
		break;
	case WSAEADDRNOTAVAIL:
		error_string = "WSAEADDRNOTAVAIL";
		break;
	case WSAENETDOWN:
		error_string = "WSAENETDOWN";
		break;
	case WSAENETUNREACH:
		error_string = "WSAENETUNREACH";
		break;
	case WSAENETRESET:
		error_string = "WSAENETRESET";
		break;
	case WSAECONNABORTED:
		error_string = "WSAECONNABORTED";
		break;
	case WSAECONNRESET:
		error_string = "WSAECONNRESET";
		break;
	case WSAENOBUFS:
		error_string = "WSAENOBUFS";
		break;
	case WSAEISCONN:
		error_string = "WSAEISCONN";
		break;
	case WSAENOTCONN:
		error_string = "WSAENOTCONN";
		break;
	case WSAESHUTDOWN:
		error_string = "WSAESHUTDOWN";
		break;
	case WSAETOOMANYREFS:
		error_string = "WSAETOOMANYREFS";
		break;
	case WSAETIMEDOUT:
		error_string = "WSAETIMEDOUT";
		break;
	case WSAECONNREFUSED:
		error_string = "WSAECONNREFUSED";
		break;
	case WSAELOOP:
		error_string = "WSAELOOP";
		break;
	case WSAENAMETOOLONG:
		error_string = "WSAENAMETOOLONG";
		break;
	case WSAEHOSTDOWN:
		error_string = "WSAEHOSTDOWN";
		break;
	case WSAEHOSTUNREACH:
		error_string = "WSAEHOSTUNREACH";
		break;
	case WSAENOTEMPTY:
		error_string = "WSAENOTEMPTY";
		break;
	case WSAEPROCLIM:
		error_string = "WSAEPROCLIM";
		break;
	case WSAEUSERS:
		error_string = "WSAEUSERS";
		break;
	case WSAEDQUOT:
		error_string = "WSAEDQUOT";
		break;
	case WSAESTALE:
		error_string = "WSAESTALE";
		break;
	case WSAEREMOTE:
		error_string = "WSAEREMOTE";
		break;
	case WSASYSNOTREADY:
		error_string = "WSASYSNOTREADY";
		break;
	case WSAVERNOTSUPPORTED:
		error_string = "WSAVERNOTSUPPORTED";
		break;
	case WSANOTINITIALISED:
		error_string = "WSANOTINITIALISED";
		break;
	case WSAEDISCON:
		error_string = "WSAEDISCON";
		break;
	case WSAENOMORE:
		error_string = "WSAENOMORE";
		break;
	case WSAECANCELLED:
		error_string = "WSAECANCELLED";
		break;
	case WSAEINVALIDPROCTABLE:
		error_string = "WSAEINVALIDPROCTABLE";
		break;
	case WSAEINVALIDPROVIDER:
		error_string = "WSAEINVALIDPROVIDER";
		break;
	case WSAEPROVIDERFAILEDINIT:
		error_string = "WSAEPROVIDERFAILEDINIT";
		break;
	case WSASYSCALLFAILURE:
		error_string = "WSASYSCALLFAILURE";
		break;
	case WSASERVICE_NOT_FOUND:
		error_string = "WSASERVICE_NOT_FOUND";
		break;
	case WSATYPE_NOT_FOUND:
		error_string = "WSATYPE_NOT_FOUND";
		break;
	case WSA_E_NO_MORE:
		error_string = "WSA_E_NO_MORE";
		break;
	case WSA_E_CANCELLED:
		error_string = "WSA_E_CANCELLED";
		break;
	case WSAEREFUSED:
		error_string = "WSAEREFUSED";
		break;
	case WSAHOST_NOT_FOUND:
		error_string = "WSAHOST_NOT_FOUND";
		break;
	case WSATRY_AGAIN:
		error_string = "WSATRY_AGAIN";
		break;
	case WSANO_RECOVERY:
		error_string = "WSANO_RECOVERY";
		break;
	case WSANO_DATA:
		error_string = "WSANO_DATA";
		break;
	case WSA_QOS_RECEIVERS:
		error_string = "WSA_QOS_RECEIVERS";
		break;
	case WSA_QOS_SENDERS:
		error_string = "WSA_QOS_SENDERS";
		break;
	case WSA_QOS_NO_SENDERS:
		error_string = "WSA_QOS_NO_SENDERS";
		break;
	case WSA_QOS_NO_RECEIVERS:
		error_string = "WSA_QOS_NO_RECEIVERS";
		break;
	case WSA_QOS_REQUEST_CONFIRMED:
		error_string = "WSA_QOS_REQUEST_CONFIRMED";
		break;
	case WSA_QOS_ADMISSION_FAILURE:
		error_string = "WSA_QOS_ADMISSION_FAILURE";
		break;
	case WSA_QOS_POLICY_FAILURE:
		error_string = "WSA_QOS_POLICY_FAILURE";
		break;
	case WSA_QOS_BAD_STYLE:
		error_string = "WSA_QOS_BAD_STYLE";
		break;
	case WSA_QOS_BAD_OBJECT:
		error_string = "WSA_QOS_BAD_OBJECT";
		break;
	case WSA_QOS_TRAFFIC_CTRL_ERROR:
		error_string = "WSA_QOS_TRAFFIC_CTRL_ERROR";
		break;
	case WSA_QOS_GENERIC_ERROR:
		error_string = "WSA_QOS_GENERIC_ERROR";
		break;
	case WSA_IO_PENDING:
		error_string = "WSA_IO_PENDING";
		break;
	case WSA_IO_INCOMPLETE:
		error_string = "WSA_IO_INCOMPLETE";
		break;
	case WSA_INVALID_HANDLE:
		error_string = "WSA_INVALID_HANDLE";
		break;
	case WSA_INVALID_PARAMETER:
		error_string = "WSA_INVALID_PARAMETER";
		break;
	case WSA_NOT_ENOUGH_MEMORY:
		error_string = "WSA_NOT_ENOUGH_MEMORY";
		break;
	case WSA_OPERATION_ABORTED:
		error_string = "WSA_OPERATION_ABORTED";
		break;
	case WSA_INVALID_EVENT:
		error_string = "WSA_INVALID_EVENT";
		break;
	case WSA_MAXIMUM_WAIT_EVENTS:
		error_string = "WSA_MAXIMUM_WAIT_EVENTS";
		break;
	case -1:
		error_string = "WSA_WAIT_FAILED";
		break;
	case WSA_WAIT_IO_COMPLETION:
		error_string = "WSA_WAIT_IO_COMPLETION";
		break;
	case WSA_WAIT_TIMEOUT:
		error_string = "WSA_WAIT_TIMEOUT";
		break;
	}

	return error_string;
}

/* ---------- private code */

static short get_next_available_set_array_index(transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 408, set!=NULL);

	/* an original bug: in a full set this is the index after the last one, which the caller writes to */
	return set->max_index > set->array_size - 1 ? NONE : set->max_index + 1;
}

static int __cdecl poll_endpoint_array_compare_proc(void const *a, void const *b)
{
	a = *(void const *const *)a;
	b = *(void const *const *)b;

	if (a == NULL && b != NULL)
	{
		return 1;
	}
	else if (a != NULL && b == NULL)
	{
		return -1;
	}

	return 0;
}
