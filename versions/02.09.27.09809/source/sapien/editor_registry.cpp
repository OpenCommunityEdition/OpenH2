/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE ".\\editor_registry.cpp"

/* ---------- globals */

static HKEY editor_registry_key;

/* ---------- code */

#pragma optimize("", off)

void editor_initialize_registry(void)
{
	DWORD ignored;
	HKEY software_handle;
	HKEY bungie_handle;
	HKEY sapien_handle;
	unsigned long test_value;

	GetCurrentDirectory(MAX_PATH, current_directory);

	if (RegOpenKeyEx(HKEY_CURRENT_USER, "software", 0, KEY_READ | KEY_WRITE, &software_handle) == ERROR_SUCCESS)
	{
		if (RegCreateKeyEx(software_handle, "bungie", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_READ | KEY_WRITE, NULL, &bungie_handle, &ignored) == ERROR_SUCCESS)
		{
			RegCreateKeyEx(bungie_handle, "sapien", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_READ | KEY_WRITE, NULL, &sapien_handle, &ignored);
		}
	}

	if (software_handle)
	{
		RegCloseKey(software_handle);
	}

	if (bungie_handle)
	{
		RegCloseKey(bungie_handle);
	}

	if (sapien_handle)
	{
		editor_registry_key = sapien_handle;
	}

	test_value = 0;
	editor_set_registry_data("blah", 0xDEADBEEF);
	editor_get_registry_data("blah", &test_value);
	match_vwarn(THIS_FILE, 45, test_value == 0xDEADBEEF, "### BENIGN (but let mat know) Uhh, something screwy is happening with the registry...");
}

#pragma optimize("", on)

bool editor_get_registry_binary(char const *name, void *data, int size)
{
	DWORD read = size;
	DWORD type = REG_BINARY;

	if (RegQueryValueEx(editor_registry_key, name, NULL, &type, (BYTE *)data, &read) == ERROR_SUCCESS)
	{
		match_assert(THIS_FILE, 60, type==REG_BINARY);

		return read == size;
	}

	return false;
}

bool editor_set_registry_binary(char const *name, void const *data, int size)
{
	return RegSetValueEx(editor_registry_key, name, 0, REG_BINARY, (BYTE const *)data, size) == ERROR_SUCCESS;
}

bool editor_get_registry_string(char const *name, char *string, int *size)
{
	LONG read = *size;

	if (RegQueryValue(editor_registry_key, name, string, &read) == ERROR_SUCCESS)
	{
		match_assert(THIS_FILE, 77, read<=*size);

		return read <= *size;
	}

	return false;
}

bool editor_set_registry_string(char const *name, char *string)
{
	return RegSetValue(editor_registry_key, name, REG_SZ, string, strlen(string)) == ERROR_SUCCESS;
}
