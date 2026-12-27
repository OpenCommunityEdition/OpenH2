/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h"
#include "memory/secure_signature.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\secure_signature.cpp"

#ifdef _XBOX

/* ---------- globals */

static HANDLE g_secure_signature_process_handle = INVALID_HANDLE_VALUE;

/* ---------- public code */

bool secure_signature_process_begin(long signature_type)
{
	match_assert(THIS_FILE, 23, g_secure_signature_process_handle==INVALID_HANDLE_VALUE);

	g_secure_signature_process_handle = XCalculateSignatureBegin(XCALCSIG_FLAG_NON_ROAMABLE);

	return g_secure_signature_process_handle != INVALID_HANDLE_VALUE;
}

bool secure_signature_process_update(unsigned int buffer_size, unsigned char *buffer)
{
	DWORD result;

	match_assert(THIS_FILE, 40, g_secure_signature_process_handle!=INVALID_HANDLE_VALUE);

	result = XCalculateSignatureUpdate(g_secure_signature_process_handle, buffer, buffer_size);

	return result == ERROR_SUCCESS;
}

bool secure_signature_process_end(s_secure_signature *signature)
{
	DWORD result;

	match_assert(THIS_FILE, 50, g_secure_signature_process_handle!=INVALID_HANDLE_VALUE);

	result = XCalculateSignatureEnd(g_secure_signature_process_handle, signature);
	g_secure_signature_process_handle = INVALID_HANDLE_VALUE;

	return result == ERROR_SUCCESS;
}

#else

/* the Windows programs have no key: their signature is a checksum */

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

bool secure_signature_process_update(unsigned int buffer_size, unsigned char *buffer)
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

/* Nothing calls this one: its name is a guess, and it may as well be the first function of the next file in the program, pc_file_system.cpp. */
bool secure_signature_unused(void)
{
	return false;
}

#endif
