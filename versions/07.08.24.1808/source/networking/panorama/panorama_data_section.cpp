/* Two functions between network_session_manager and panorama_user_profile that no assertion or string names: the names of the file and of the functions are guesses. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/panorama_data_section.h"

/* ---------- prototypes */

extern "C"
{
	long __stdcall XLiveRegisterDataSection(wchar_t const *name, void *data, unsigned long data_size);
	long __stdcall XLiveUnregisterDataSection(wchar_t const *name);
}

/* ---------- public code */

bool panorama_register_data_section(void *data, unsigned long data_size, wchar_t const *name)
{
	if (data != NULL && data_size != 0 && name != NULL)
	{
		return XLiveRegisterDataSection(name, data, data_size) >= 0;
	}

	return false;
}

bool panorama_unregister_data_section(wchar_t const *name)
{
	if (name == NULL)
	{
		return false;
	}

	return XLiveUnregisterDataSection(name) >= 0;
}
