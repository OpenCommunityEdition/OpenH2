#ifndef __LICENSING_H__
#define __LICENSING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "shell/shell.h"
#include <windows.h>
#endif

/* ---------- constants */

/* They keep the sound going while the licensing service blocks (licensing.cpp, the game only); the names are ours. */
void licensing_start_sound_thread(void);
void licensing_stop_sound_thread(void);

/* An assertion names _licsec_TOTAL_SIZE; the others are ours. */
enum
{
	_licsec_unknown0 = 0,
	_licsec_unlicensed,
	_licsec_TOTAL_SIZE
};

#ifndef TAG_BUILD

/* ---------- types */

/* Windows Live's protected buffers and the software licensing of Windows Vista (sldl_dll.dll): declared here, because the project has no header of them. The names of the functions of sldl_dll.dll are
   in the table of imports, those of xlive.dll are the known ones of its ordinals 5016, 5018 and 5019. */
struct XLIVE_PROTECTED_BUFFER;
typedef void *HSLC;

struct SL_LICENSING_STATUS
{
	GUID SkuId;
	long eStatus;
	DWORD dwGraceTime;
	DWORD dwTotalGraceDays;
	HRESULT hrReason;
	UINT64 qwValidityExpiration;
};

enum
{
	k_sl_licensing_status_licensed = 1
};

/* ---------- prototypes */

extern "C"
{
	HRESULT __stdcall XLivePBufferAllocate(ULONG size, XLIVE_PROTECTED_BUFFER **buffer);
	HRESULT __stdcall XLivePBufferGetByte(XLIVE_PROTECTED_BUFFER *buffer, ULONG offset, BYTE *value);
	HRESULT __stdcall XLivePBufferSetByte(XLIVE_PROTECTED_BUFFER *buffer, ULONG offset, BYTE value);
	HRESULT __stdcall SLDLOpen(HSLC *handle);
	HRESULT __stdcall SLDLClose(HSLC handle);
	HRESULT __stdcall SLDLConsumeRight(HSLC handle, GUID const *application_id, GUID const *sku_id, PCWSTR right_name, void *reserved);
	HRESULT __stdcall SLDLGetLicensingStatusInformation(HSLC handle, GUID const *application_id, GUID const *sku_id, PCWSTR right_name, UINT *count, SL_LICENSING_STATUS **statuses);
}

/* ---------- globals */

extern XLIVE_PROTECTED_BUFFER *g_licsec;

/* the application's number for the licensing service */
static GUID const k_licensing_application_id = { 0x41b08c6e, 0x7e7a, 0x44aa, { 0x8f, 0x1f, 0xad, 0x23, 0x14, 0xe0, 0x14, 0xe0 } };

/* ---------- inlines */

/* forced: they are inline in every function that uses them, however large */

static __forceinline bool licensing_initialize(void)
{
	match_line_base(110);

	HRESULT hr = XLivePBufferAllocate(_licsec_TOTAL_SIZE, &g_licsec);

	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 6, SUCCEEDED(hr));

	for (long offset = 0; offset < _licsec_TOTAL_SIZE; offset++)
	{
		XLivePBufferSetByte(g_licsec, offset, false);
	}

	return SUCCEEDED(hr);
}

static __forceinline bool licensing_is_valid(void)
{
	bool licensed = false;
	UINT number_of_statuses;
	SL_LICENSING_STATUS *statuses = NULL;
	HSLC license_context = NULL;
	HRESULT hr = SLDLOpen(&license_context);

	if (SUCCEEDED(hr))
	{
		hr = SLDLConsumeRight(license_context, &k_licensing_application_id, NULL, NULL, NULL);
	}

	if (SUCCEEDED(hr))
	{
		hr = SLDLGetLicensingStatusInformation(license_context, NULL, NULL, NULL, &number_of_statuses, &statuses);
	}

	if (license_context)
	{
		SLDLClose(license_context);
	}

	if (SUCCEEDED(hr) && statuses)
	{
		for (UINT index = 0; index < number_of_statuses; index++)
		{
			if (statuses[index].eStatus == k_sl_licensing_status_licensed)
			{
				licensed = true;
				break;
			}
		}

		LocalFree(statuses);
	}

	return licensed;
}

static __forceinline bool licensing_get(long offset)
{
	match_line_base(144);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	bool value = false;
	HRESULT hr = XLivePBufferGetByte(g_licsec, offset, (BYTE *)&value);

	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 8, SUCCEEDED(hr));

	return value;
}

static __forceinline void licensing_set(long offset, bool value)
{
	match_line_base(163);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	HRESULT hr = XLivePBufferSetByte(g_licsec, offset, value);

	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 7, SUCCEEDED(hr));
}

/* the game was licensed when it started and is not any more */
static __forceinline void licensing_update(void)
{
	if (shell_application_type() == _shell_application_game && !licensing_get(_licsec_unknown0))
	{
		if (!licensing_is_valid())
		{
			licensing_set(_licsec_unlicensed, true);
		}
	}
}

#else

/* ---------- globals */

extern bool g_licsec[_licsec_TOTAL_SIZE];

/* ---------- inlines */

/* static, as sapien has licensing_update twice, in shell and in player_profile; nothing is left of it in the tools */
static inline void licensing_update(void)
{
}

static inline bool licensing_is_valid(void)
{
	bool valid = true;

	return valid;
}

static inline bool licensing_initialize(void)
{
	return true;
}

static inline void licensing_set(long offset, bool value)
{
	match_line_base(163);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	g_licsec[offset] = value;
}

static inline bool licensing_get(long offset)
{
	match_line_base(144);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	return g_licsec[offset];
}

#endif

#endif // __LICENSING_H__
