#pragma once

/* ---------- constants */

enum
{
	SECURE_SIGNATURE_SIZE = 20
};

/* ---------- types */

struct s_secure_signature
{
	unsigned char data[SECURE_SIGNATURE_SIZE];
};

/* ---------- prototypes */

bool secure_signature_process_begin(long signature_type);
bool secure_signature_process_update(size_t buffer_size, unsigned char *buffer);
bool secure_signature_process_end(s_secure_signature *signature);
