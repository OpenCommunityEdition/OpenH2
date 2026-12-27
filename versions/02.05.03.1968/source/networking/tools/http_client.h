#ifndef __HTTP_CLIENT_H__
#define __HTTP_CLIENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/transport/transport.h"

#include <stdio.h>

/* ---------- constants */

enum
{
	_http_request_get = 0,
	_http_request_post,
	NUMBER_OF_HTTP_REQUEST_TYPES
};

/* ---------- forward declarations */

struct transport_endpoint;

/* ---------- types */

struct http_request_parameters
{
	short request_type;
	byte through_proxy;
	transport_address address;
	char *host_name;
	char *url;
	char *mime_header;
	char *mime_footer;
	FILE *post_stream;
};

/* ---------- prototypes */

byte http_client_process_request(http_request_parameters *request_parameters, void *output_buffer, long *output_buffer_size, byte *content_is_text, byte *submission_rejected);
void http_url_encode(char *url, char *encoded_url, long maximum_encoded_url_length);
short endpoint_read_patiently(transport_endpoint *endpoint, byte *buffer, short length, unsigned long milliseconds_timeout);

#endif // __HTTP_CLIENT_H__
