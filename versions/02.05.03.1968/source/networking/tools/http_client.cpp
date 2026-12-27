/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads_windows.h"
#include "networking/tools/http_client.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_endpoint_winsock.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\networking\\tools\\http_client.cpp"

enum
{
	k_http_buffer_size = 2048,
	k_http_reply_timeout = 5000,
	k_http_content_timeout = 1000
};

/* ---------- prototypes */

static byte submit_http_get(http_request_parameters *request_parameters, char *url, char *host_name, transport_endpoint *endpoint);
static byte submit_http_post(http_request_parameters *request_parameters, char *url, char *host_name, transport_endpoint *endpoint, byte *submission_rejected);

/* ---------- public code */

byte http_client_process_request(http_request_parameters *request_parameters, void *output_buffer, long *output_buffer_size, byte *content_is_text, byte *submission_rejected)
{
	byte success = false;
	char host_name[128];
	char *url;
	short i;

	match_assert(THIS_FILE, 55, request_parameters != NULL);
	match_assert(THIS_FILE, 56, request_parameters->url != NULL);
	match_assert(THIS_FILE, 57, (request_parameters->request_type>=0) && (request_parameters->request_type<NUMBER_OF_HTTP_REQUEST_TYPES));
	match_assert(THIS_FILE, 58, output_buffer_size != NULL);
	match_assert(THIS_FILE, 59, content_is_text != NULL);
	match_assert(THIS_FILE, 60, submission_rejected != NULL);

	*content_is_text = false;
	*submission_rejected = false;
	host_name[0] = '\0';
	url = request_parameters->url;

	if (request_parameters->host_name != NULL)
	{
		strncpy(host_name, request_parameters->host_name, sizeof(host_name));
		host_name[sizeof(host_name) - 1] = '\0';
	}
	else
	{
		i = (short)strlen("http://");
		if (csstrnicmp(url, "http://", i) == 0)
		{
			short j;

			for (j = 0; j < sizeof(host_name) - 1 && url[i] != '\0' && url[i] != '/' && url[i] != '\\'; i++, j++)
			{
				host_name[j] = url[i];
			}
			host_name[j] = '\0';

			if (!request_parameters->through_proxy)
			{
				url += i;
			}
		}
	}

	if (host_name[0] != '\0')
	{
		transport_endpoint *endpoint = transport_endpoint_create(_transport_type_tcp);
		if (endpoint != NULL)
		{
			if (transport_endpoint_connect(endpoint, &request_parameters->address))
			{
				byte request_sent;

				switch (request_parameters->request_type)
				{
				case _http_request_get:
					request_sent = submit_http_get(request_parameters, url, host_name, endpoint);
					break;
				case _http_request_post:
					request_sent = submit_http_post(request_parameters, url, host_name, endpoint, submission_rejected);
					break;
				default:
					request_sent = false;
					break;
				}

				if (request_sent)
				{
					if (transport_endpoint_set_blocking(endpoint, false))
					{
						char const *header_end = "\r\n\r\n";
						char response[k_http_buffer_size];
						long result = endpoint_read_patiently(endpoint, (byte *)response, sizeof(response), k_http_reply_timeout);

						if (result > 0)
						{
							char *content_length_strings[] = { "content-length:", "Content-Length:", "Content-length:", NULL };
							char *content_type_strings[] = { "content-type:", "Content-Type:", "Content-type:", NULL };
							char *content_length = NULL;
							char *content_type = NULL;
							char *content_start = NULL;

							response[sizeof(response) - 1] = '\0';

							for (i = 0; content_length_strings[i] != NULL; i++)
							{
								content_length = strstr(response, content_length_strings[i]);
								if (content_length != NULL)
								{
									break;
								}
							}
							for (i = 0; content_type_strings[i] != NULL; i++)
							{
								content_type = strstr(response, content_type_strings[i]);
								if (content_type != NULL)
								{
									break;
								}
							}
							content_start = strstr(response, header_end);

							if (content_length == NULL)
							{
								error(_error_log, "failed to read content-length in reply header\n\turl= %s", url);
							}
							else if (content_type == NULL)
							{
								error(_error_log, "failed to read content-type in reply header\n\turl= %s", url);
							}
							else if (content_start == NULL)
							{
								error(_error_log, "unable to determine content start because this code only allows up to %d of HTTP header\n\turl= %s", sizeof(response), url);
							}
							else
							{
								byte is_text = false;
								long content_size;

								while (!isspace(*content_type))
								{
									content_type++;
								}
								content_type++;
								is_text = csstrnicmp(content_type, "text/", 5) == 0;

								while (*content_length++ != ':')
								{
								}
								content_size = strtol(content_length, NULL, 10);
								content_start += strlen(header_end);

								if (content_size > 0)
								{
									long required_size = content_size;

									if (is_text)
									{
										required_size += 4;
									}
									success = true;

									if (output_buffer != NULL && *output_buffer_size >= required_size)
									{
										byte *output_pointer = (byte *)output_buffer;
										long header_length = content_start - response;
										long remaining_bytes;

										result -= header_length;
										match_assert(THIS_FILE, 205, result >= 0);

										if (result > 0)
										{
											if (result > content_size)
											{
												result = content_size;
											}
											csmemcpy(output_pointer, content_start, result);
										}

										remaining_bytes = content_size - result;
										if (remaining_bytes > 0 && transport_endpoint_connected(endpoint))
										{
											result = endpoint_read_patiently(endpoint, &output_pointer[result], (short)remaining_bytes, k_http_content_timeout);
											if (result == remaining_bytes)
											{
												*output_buffer_size = content_size;
												*content_is_text = is_text;
												if (is_text)
												{
													csmemset(&output_pointer[content_size], 0, 4);
												}
											}
											else
											{
												error(_error_log, "failed to read complete reply");
												*output_buffer_size = NONE;
											}
										}
										else
										{
											*output_buffer_size = result;
											*content_is_text = is_text;
											if (is_text)
											{
												csmemset(&output_pointer[content_size], 0, 4);
											}
										}
									}
									else
									{
										*output_buffer_size = NONE;
									}
								}
								else
								{
									error(_error_log, "invalid content length (%ld)", content_length);
								}
							}
						}
						else
						{
							error(_error_log, "error reading HTTP response header");
						}
					}
					else
					{
						error(_error_log, "error setting endpoint to non-blocking");
					}
				}
				else
				{
					error(_error_log, "error sending HTTP request string");
				}
			}
			else
			{
				error(_error_log, "connect() to '%s' failed", request_parameters->host_name);
			}

			transport_endpoint_delete(endpoint);
		}
	}
	else
	{
		error(_error_log, "http host name not specified");
	}

	return success;
}

void http_url_encode(char *url, char *encoded_url, long maximum_encoded_url_length)
{
	byte in_query = false;
	long url_index;
	long encoded_index;

	match_assert(THIS_FILE, 306, url != NULL);
	match_assert(THIS_FILE, 307, encoded_url != NULL);

	for (url_index = encoded_index = 0; encoded_index < maximum_encoded_url_length; url_index++, encoded_index++)
	{
		if (in_query)
		{
			if (isalnum(url[url_index]) || url[url_index] == '&' || url[url_index] == '=')
			{
				encoded_url[encoded_index] = url[url_index];
			}
			else if (isspace(url[url_index]))
			{
				encoded_url[encoded_index] = '+';
			}
			else if (url[url_index] == '\0')
			{
				encoded_url[encoded_index] = '\0';
				break;
			}
			else if (encoded_index < maximum_encoded_url_length - 2)
			{
				encoded_url[encoded_index] = '%';
				encoded_index++;
				encoded_url[encoded_index] = (url[url_index] >> 4) > 9 ? (url[url_index] >> 4) + ('A' - 10) : (url[url_index] >> 4) + '0';
				encoded_index++;
				encoded_url[encoded_index] = (url[url_index] & 0xF) > 9 ? (url[url_index] & 0xF) + ('A' - 10) : (url[url_index] & 0xF) + '0';
			}
			else
			{
				encoded_url[encoded_index] = '\0';
				break;
			}
		}
		else
		{
			if (url[url_index] == '?')
			{
				in_query = true;
			}
			encoded_url[encoded_index] = url[url_index];
			if (url[url_index] == '\0')
			{
				break;
			}
		}
	}

	encoded_url[maximum_encoded_url_length - 1] = '\0';
}

/* ---------- private code */

static byte submit_http_get(http_request_parameters *request_parameters, char *url, char *host_name, transport_endpoint *endpoint)
{
	char const *get_request = "GET %s HTTP/1.0\nUser-Agent: Bungie Internet eXploder\nHost: %s\n\n";
	char http_header[k_http_buffer_size];
	long header_length;
	long sent;
	byte succeeded;

	_snprintf(http_header, sizeof(http_header), get_request, url, host_name);
	http_header[sizeof(http_header) - 1] = '\0';

	header_length = strlen(http_header);
	sent = transport_endpoint_write(endpoint, http_header, (short)header_length);
	succeeded = sent == header_length;

	return succeeded;
}

static byte submit_http_post(http_request_parameters *request_parameters, char *url, char *host_name, transport_endpoint *endpoint, byte *submission_rejected)
{
	byte success = false;
	long content_length = 0;
	long post_data_length;

	match_assert(THIS_FILE, 399, request_parameters->mime_header != NULL);
	match_assert(THIS_FILE, 400, request_parameters->mime_footer != NULL);
	match_assert(THIS_FILE, 401, request_parameters->post_stream != NULL);

	if (fseek(request_parameters->post_stream, 0, SEEK_END) == 0)
	{
		post_data_length = ftell(request_parameters->post_stream);
		content_length = post_data_length;
		rewind(request_parameters->post_stream);
	}

	if (content_length > 0)
	{
		char boundary[70];
		char http_header[k_http_buffer_size];
		unsigned long i;
		long header_length;
		long result;

		content_length += strlen(request_parameters->mime_header);
		content_length += strlen(request_parameters->mime_footer);

		for (i = 0; i < sizeof(boundary); i++)
		{
			if (!isspace(request_parameters->mime_header[i]))
			{
				boundary[i] = request_parameters->mime_header[i];
			}
			else
			{
				break;
			}
		}
		match_assert(THIS_FILE, 431, i < sizeof(boundary));
		match_assert(THIS_FILE, 432, strlen(boundary) > 2);
		boundary[i] = '\0';

		_snprintf(
			http_header,
			sizeof(http_header),
			"POST %s HTTP/1.1\r\nHost: %s\r\nAccept: */*\r\nAccept-Language: en\r\nPragma: no-cache\r\nConnection: Keep-Alive\r\nExpect: 100-continue\r\nUser-Agent: Mozilla/4.0 (compatible; Bungie Internet eXploder; XBox)\r\nContent-type: multipart/form-data; boundary=%s\r\nContent-length: %ld\r\n\r\n",
			url,
			host_name,
			&boundary[2],
			content_length);
		http_header[sizeof(http_header) - 1] = '\0';

		header_length = strlen(http_header);
		result = transport_endpoint_write(endpoint, http_header, (short)header_length);
		if (result == header_length)
		{
			if (transport_endpoint_set_blocking(endpoint, false))
			{
				long result = endpoint_read_patiently(endpoint, (byte *)http_header, sizeof(http_header), k_http_reply_timeout);
				if (result > 0)
				{
					http_header[result - 1] = '\0';
					if (strstr(http_header, "100 Continue"))
					{
						if (transport_endpoint_set_blocking(endpoint, true))
						{
							header_length = strlen(request_parameters->mime_header);
							result = transport_endpoint_write(endpoint, request_parameters->mime_header, (short)header_length);
							if (result == header_length)
							{
								success = true;
								while (post_data_length > 0 && success)
								{
									unsigned int bytes_to_send = MIN(post_data_length, k_http_buffer_size);

									if (fread(http_header, 1, bytes_to_send, request_parameters->post_stream) == bytes_to_send)
									{
										long buffer_offset = 0;

										while (bytes_to_send > 0)
										{
											result = transport_endpoint_write(endpoint, &http_header[buffer_offset], (short)bytes_to_send);
											if (result > 0)
											{
												bytes_to_send -= result;
												post_data_length -= result;
												buffer_offset += result;
											}
											else
											{
												error(_error_silent, "submit_http_post() failed to write data from post stream");
												success = false;
												break;
											}
										}
									}
									else
									{
										error(_error_silent, "submit_http_post() failed to read data from post stream");
										success = false;
										break;
									}
								}

								if (success)
								{
									header_length = strlen(request_parameters->mime_footer);
									result = transport_endpoint_write(endpoint, request_parameters->mime_footer, (short)header_length);
									success = result == header_length;
								}
								rewind(request_parameters->post_stream);
							}
							else
							{
								error(_error_silent, "submit_http_post() failed to submit post buffer (send %ld of %ld bytes)", result, header_length);
								success = false;
							}
						}
						else
						{
							error(_error_silent, "submit_http_post() failed to set endpoint to 'blocking'");
						}
					}
					else
					{
						error(_error_silent, "submit_http_post(): HTTP server has refused to accept POST data");
						*submission_rejected = true;
					}
				}
			}
			else
			{
				error(_error_silent, "submit_http_post() failed to set endpoint to 'non-blocking'");
			}
		}
		else
		{
			error(_error_silent, "submit_http_post() failed to send HTTP headers");
		}
	}
	else
	{
		error(_error_silent, "submit_http_post() failed: content-length= %ld", content_length);
	}

	return success;
}

short endpoint_read_patiently(transport_endpoint *endpoint, byte *buffer, short length, unsigned long milliseconds_timeout)
{
	unsigned long start_time = system_milliseconds();
	short total_bytes_read = 0;
	short bytes_remaining = length;

	do
	{
		short bytes_read = transport_endpoint_read(endpoint, buffer, bytes_remaining);
		if (bytes_read > 0)
		{
			total_bytes_read += bytes_read;
			bytes_remaining -= bytes_read;
		}
		else if (bytes_read == _transport_readwrite_error_would_block)
		{
			unsigned long milliseconds_to_pause = FLOOR(milliseconds_timeout / 4, 10);
			process_pause(milliseconds_to_pause);
		}
		else
		{
			break;
		}
	} while (bytes_remaining > 0 && system_milliseconds() < start_time + milliseconds_timeout);

	return total_bytes_read;
}
