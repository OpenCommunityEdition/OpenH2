/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h"
#include "memory/secure_signature.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\secure_signature.cpp"

/* ---------- globals */

static unsigned long g_secure_signature_crc_reference;
static bool g_secure_signature_crc_reference_valid = false;

/* ---------- public code */

bool secure_signature_process_begin(long signature_type)
{
	match_assert(THIS_FILE, 109, !g_secure_signature_crc_reference_valid);

	crc_new(&g_secure_signature_crc_reference);
	g_secure_signature_crc_reference_valid = true;

	return true;
}

bool secure_signature_process_update(size_t buffer_size, unsigned char *buffer)
{
	match_assert(THIS_FILE, 120, g_secure_signature_crc_reference_valid);

	crc_checksum_buffer(&g_secure_signature_crc_reference, buffer, buffer_size);

	return true;
}

bool secure_signature_process_end(s_secure_signature *signature)
{
	csmemset(signature, 0, sizeof(*signature));
	csmemcpy(signature, &g_secure_signature_crc_reference, sizeof(g_secure_signature_crc_reference));
	g_secure_signature_crc_reference_valid = false;

	return true;
}
