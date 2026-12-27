/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_registry.cpp"

/* ---------- globals */

static HKEY editor_registry_key;

/* ---------- code */

void editor_initialize_registry(void)
{
	match_line_base(10);

	HKEY hSoftKey;
	HKEY hCompanyKey;
	HKEY hAppKey;
	DWORD dw;
	unsigned long blah;

	GetCurrentDirectory(MAX_PATH, current_directory);
	hCompanyKey = NULL;
	hAppKey = NULL;

	if (RegOpenKeyEx(HKEY_CURRENT_USER, _T("software"), 0, KEY_READ | KEY_WRITE, &hSoftKey) == ERROR_SUCCESS)
	{
		if (RegCreateKeyEx(hSoftKey, _T("bungie"), 0, NULL, REG_OPTION_NON_VOLATILE, KEY_READ | KEY_WRITE, NULL, &hCompanyKey, &dw) == ERROR_SUCCESS)
		{
			RegCreateKeyEx(hCompanyKey, _T("sapien"), 0, NULL, REG_OPTION_NON_VOLATILE, KEY_READ | KEY_WRITE, NULL, &hAppKey, &dw);
		}
	}

	if (hSoftKey)
	{
		RegCloseKey(hSoftKey);
	}

	if (hCompanyKey)
	{
		RegCloseKey(hCompanyKey);
	}

	if (hAppKey)
	{
		editor_registry_key = hAppKey;
	}

	blah = 0;
	editor_set_registry_data(_T("blah"), 0xDEADBEEF);
	editor_get_registry_data(_T("blah"), &blah);
	match_vwarn(THIS_FILE, __LINE__Var + 35, blah == 0xDEADBEEF, "### BENIGN (but let mat know) Uhh, something screwy is happening with the registry...");
}

bool editor_get_registry_binary(wchar_t const *name, void *data, int size)
{
	match_line_base(51);

	DWORD expected_size = size;
	DWORD read = size;
	DWORD type = REG_BINARY;
	LONG result = RegQueryValueEx(editor_registry_key, name, NULL, &type, (BYTE *)data, &read);

	if (result == ERROR_SUCCESS)
	{
		match_assert(THIS_FILE, __LINE__Var + 9, type==REG_BINARY);

		return read == expected_size;
	}

	return false;
}

bool editor_set_registry_binary(wchar_t const *name, void const *data, int size)
{
	return RegSetValueEx(editor_registry_key, name, 0, REG_BINARY, (BYTE const *)data, size) == ERROR_SUCCESS;
}

bool editor_get_registry_string(wchar_t const *name, wchar_t *string, int *size)
{
	match_line_base(72);

	LONG read = *size;

	if (RegQueryValue(editor_registry_key, name, string, &read) == ERROR_SUCCESS)
	{
		match_assert(THIS_FILE, __LINE__Var + 5, read<=*size);

		return read <= *size;
	}

	return false;
}

bool editor_set_registry_string(wchar_t const *name, wchar_t const *string)
{
	return RegSetValue(editor_registry_key, name, REG_SZ, string, wcslen(string)) == ERROR_SUCCESS;
}
