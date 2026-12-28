/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "hs/hs.h"
#include "networking/tools/telnet_console.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

#include <ctype.h>

/* ---------- constants */

enum
{
	k_maximum_telnet_clients = 1,
	k_telnet_client_buffer_size = 128,
	k_telnet_port = 23,
	k_telnet_end_of_transmission = 4,
	k_telnet_read_buffer_size = 128,
};

/* ---------- types */

struct s_telnet_client
{
	transport_endpoint *endpoint;
	char buffer[k_telnet_client_buffer_size];
};

struct s_telnet_console_globals
{
	transport_endpoint *listening_endpoint;
	s_telnet_client clients[k_maximum_telnet_clients];
	bool initialized;
};

/* ---------- prototypes */

void telnet_console_transport_shutdown(void *context);
static bool process_telnet_client_buffer(s_telnet_client *client, char *buffer, long length);

/* ---------- globals */

static s_telnet_console_globals g_telnet_console;
static bool g_in_telnet_console_print;

/* ---------- public code */

void telnet_console_initialize(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: native builds keep the game system slot without starting a developer service. */
	csmemset(&g_telnet_console, 0, sizeof(g_telnet_console));
	g_telnet_console.listening_endpoint = transport_endpoint_create(_transport_type_tcp);

	if (g_telnet_console.listening_endpoint != NULL)
	{
		transport_address listen_address;

		transport_register_transition_functions(NULL, telnet_console_transport_shutdown, NULL, NULL);
		transport_get_listen_address(&listen_address, k_telnet_port);

		if (transport_endpoint_bind(g_telnet_console.listening_endpoint, &listen_address))
		{
			if (transport_endpoint_listen(g_telnet_console.listening_endpoint))
			{
				g_telnet_console.initialized = true;
			}
			else
			{
				transport_endpoint_delete(g_telnet_console.listening_endpoint);
				g_telnet_console.listening_endpoint = NULL;
				error(_error_silent, "listen_endpoint() failed on telnet console endpoint");
			}
		}
		else
		{
			transport_endpoint_delete(g_telnet_console.listening_endpoint);
			g_telnet_console.listening_endpoint = NULL;
			error(_error_silent, "transport_endpoint_bind() failed on telnet console endpoint");
		}
	}
	else
	{
		error(_error_silent, "transport_endpoint_create() failed on telnet console endpoint");
	}
#endif
}

void telnet_console_transport_shutdown(
	void *context)
{
	telnet_console_dispose();
}

void telnet_console_dispose(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: no native transport was opened. */
	if (g_telnet_console.initialized)
	{
		if (g_telnet_console.listening_endpoint != NULL)
		{
			transport_endpoint_delete(g_telnet_console.listening_endpoint);
		}

		for (unsigned long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			if (g_telnet_console.clients[client_index].endpoint != NULL)
			{
				transport_endpoint_delete(g_telnet_console.clients[client_index].endpoint);
			}
		}
	}

	csmemset(&g_telnet_console, 0, sizeof(g_telnet_console));
#endif
}

void telnet_console_process(
	void)
{
#ifndef OPENH2_NATIVE
	/* port: the native frame loop does not poll developer services. */
	if (g_telnet_console.initialized)
	{
		if (transport_endpoint_readable(g_telnet_console.listening_endpoint))
		{
			transport_endpoint *client_endpoint = transport_endpoint_accept(g_telnet_console.listening_endpoint);

			if (client_endpoint != NULL)
			{
				bool accepted = false;

				for (unsigned long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
				{
					if (g_telnet_console.clients[client_index].endpoint == NULL)
					{
						char message[] = "Would you like to play a game?\r\n";
						short message_length = sizeof(message);
						short bytes_written = transport_endpoint_write(client_endpoint, message, message_length);

						if (bytes_written == message_length)
						{
							g_telnet_console.clients[client_index].endpoint = client_endpoint;
							g_telnet_console.clients[client_index].buffer[0] = '\0';
							accepted = true;
						}
						break;
					}
				}

				if (!accepted)
				{
					char busy_message[] = "Sorry - the maximum number of telnet clients are already connected. goodbye!\r\n";
					short bytes_written = transport_endpoint_write(client_endpoint, busy_message, (short)strlen(busy_message));
					transport_endpoint_delete(client_endpoint);
				}
			}
		}

		for (unsigned long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			if (g_telnet_console.clients[client_index].endpoint != NULL &&
				transport_endpoint_readable(g_telnet_console.clients[client_index].endpoint))
			{
				char buffer[k_telnet_read_buffer_size];
				short length = transport_endpoint_read(
					g_telnet_console.clients[client_index].endpoint,
					buffer,
					sizeof(buffer));

				if (length > 0)
				{
					if (!process_telnet_client_buffer(&g_telnet_console.clients[client_index], buffer, length))
					{
						if (g_telnet_console.clients[client_index].endpoint != NULL)
						{
							transport_endpoint_delete(g_telnet_console.clients[client_index].endpoint);
							g_telnet_console.clients[client_index].endpoint = NULL;
						}
					}
				}
				else
				{
					if (g_telnet_console.clients[client_index].endpoint != NULL)
					{
						transport_endpoint_delete(g_telnet_console.clients[client_index].endpoint);
					}
					g_telnet_console.clients[client_index].endpoint = NULL;

					error(_error_silent, "connection lost to telnet client");
				}
			}
		}
	}
#endif
}

void telnet_console_print(
	char *string)
{
#ifndef OPENH2_NATIVE
	/* port: native diagnostics stay local. */
	if (g_telnet_console.initialized && string != NULL && string[0] != '\0' && !g_in_telnet_console_print)
	{
		g_in_telnet_console_print = true;
		long length = strlen(string);

		for (unsigned long client_index = 0; client_index < NUMBEROF(g_telnet_console.clients); client_index++)
		{
			if (g_telnet_console.clients[client_index].endpoint != NULL)
			{
				short bytes_written = transport_endpoint_write(
					g_telnet_console.clients[client_index].endpoint,
					string,
					(short)length);
				bool success = false;

				if (bytes_written == length)
				{
					char const crlf[] = "\r\n";
					short const string_length = sizeof(crlf);
					bytes_written = transport_endpoint_write(
						g_telnet_console.clients[client_index].endpoint,
						crlf,
						string_length);

					if (bytes_written == string_length)
					{
						success = true;
					}
				}

				if (!success)
				{
					transport_endpoint_delete(g_telnet_console.clients[client_index].endpoint);
					g_telnet_console.clients[client_index].endpoint = NULL;
					error(_error_silent, "connection lost to telnet client");
				}
			}
		}

		g_in_telnet_console_print = false;
	}
#endif
}

/* ---------- private code */

static bool process_telnet_client_buffer(
	s_telnet_client *client,
	char *buffer,
	long length)
{
	bool result = true;

	for (long index = 0; result && index < length; index++)
	{
		bool echo = false;
		bool append = false;

		if (buffer[index] <= 127)
		{
			switch (buffer[index])
			{
			case '\n':
			case '\r':
				if (client->buffer[0] != '\0')
				{
					if (hs_compile_and_evaluate(client->buffer, true))
					{
						hs_node_gc();
					}

					client->buffer[0] = '\0';
				}
				break;

			case '\b':
				if (client->buffer[0] != '\0')
				{
					long buffer_length = strlen(client->buffer);

					if (buffer_length > 0)
					{
						client->buffer[buffer_length - 1] = '\0';
					}
				}
				break;

			case k_telnet_end_of_transmission:
				{
					char const *goodbye = "\r\nGoodbye!\r\n";

					if (client->endpoint != NULL)
					{
						transport_endpoint_write(client->endpoint, goodbye, (short)strlen(goodbye));
					}

					result = false;
				}
				break;

			default:
				if (isprint(buffer[index]))
				{
					append = true;
				}
				break;
			}
		}

		append &= result;
		echo &= result;

		if (append)
		{
			unsigned long new_length = strlen(client->buffer) + 1;

			if (new_length < k_telnet_client_buffer_size)
			{
				client->buffer[new_length - 1] = buffer[index];
				client->buffer[new_length] = '\0';
			}
			else
			{
				char const overflow_message[] = "\r\nOverflowed client command buffer; resetting command buffer\r\n";
				short const overflow_length = sizeof(overflow_message);

				client->buffer[0] = '\0';
				short bytes_written = transport_endpoint_write(client->endpoint, overflow_message, overflow_length);

				if (bytes_written != overflow_length)
				{
					error(_error_silent, "failed to write to telnet client");
					result = false;
				}
				break;
			}
		}

		if (echo)
		{
			short bytes_written = transport_endpoint_write(client->endpoint, &buffer[index], 1);

			if (bytes_written != 1)
			{
				error(_error_silent, "failed to write to telnet client");
				result = false;
			}
		}
	}

	return result;
}
