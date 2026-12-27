/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/secure_signature.h"
#include "networking/online/online_content_download_xbox.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\secure_signature.cpp"

/* ---------- globals */

static HANDLE g_secure_signature_process_handle = INVALID_HANDLE_VALUE;

/* ---------- public code */

bool secure_signature_process_begin(long flags)
{
	DWORD signature_flags = XCALCSIG_FLAG_SAVE_GAME;
	match_assert(THIS_FILE, 23, g_secure_signature_process_handle==INVALID_HANDLE_VALUE);

	if (TEST_BIT(flags, _secure_signature_non_roamable_bit))
	{
		signature_flags |= XCALCSIG_FLAG_NON_ROAMABLE;
	}
	if (TEST_BIT(flags, _secure_signature_content_bit))
	{
		signature_flags |= XCALCSIG_FLAG_CONTENT;
	}
	if (TEST_BIT(flags, _secure_signature_digest_bit))
	{
		signature_flags |= XCALCSIG_FLAG_DIGEST;
	}
	if (TEST_BIT(flags, _secure_signature_online_bit))
	{
		signature_flags |= XCALCSIG_FLAG_ONLINE;
	}

	g_secure_signature_process_handle = XCalculateSignatureBegin(signature_flags);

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

bool secure_signature_get_content_signature(s_downloaded_content const *content, char const *file_path, s_secure_signature *signature)
{
	bool success = false;

	match_assert(THIS_FILE, 69, content!=NULL);
	match_assert(THIS_FILE, 70, file_path!=NULL);
	match_assert(THIS_FILE, 71, signature!=NULL);

	HANDLE signatures = XLoadContentSignatures(content->content_dir.get_string());
	if (signatures != NULL && signatures != INVALID_HANDLE_VALUE)
	{
		byte *signature_data;
		DWORD signature_size;
		if (XLocateSignatureByName(signatures, file_path, 0, 0, &signature_data, &signature_size) &&
			signature_size == sizeof(*signature))
		{
			csmemcpy(signature, signature_data, sizeof(*signature));
			success = true;
		}
		XCloseContentSignatures(signatures);
	}

	return success;
}
