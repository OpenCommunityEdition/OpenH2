/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/secure_signature.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\memory\\secure_signature.cpp"

/* ---------- globals */

static HANDLE g_secure_signature_process_handle = INVALID_HANDLE_VALUE;

/* ---------- public code */

bool secure_signature_process_begin(void)
{
	match_assert(THIS_FILE, 18, g_secure_signature_process_handle==INVALID_HANDLE_VALUE);

	g_secure_signature_process_handle = XCalculateSignatureBegin(XCALCSIG_FLAG_NON_ROAMABLE);

	return g_secure_signature_process_handle != INVALID_HANDLE_VALUE;
}

bool secure_signature_process_update(unsigned int buffer_size, unsigned char *buffer)
{
	DWORD result;

	match_assert(THIS_FILE, 27, g_secure_signature_process_handle!=INVALID_HANDLE_VALUE);

	result = XCalculateSignatureUpdate(g_secure_signature_process_handle, buffer, buffer_size);

	return result == ERROR_SUCCESS;
}

bool secure_signature_process_end(s_secure_signature *signature)
{
	DWORD result;

	match_assert(THIS_FILE, 36, g_secure_signature_process_handle!=INVALID_HANDLE_VALUE);

	result = XCalculateSignatureEnd(g_secure_signature_process_handle, signature);
	g_secure_signature_process_handle = INVALID_HANDLE_VALUE;

	return result == ERROR_SUCCESS;
}
