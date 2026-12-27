/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_settings.h"
#include "shell/shell.h"
#include "sound/sound_preferences.h"
#include <windows.h>

/* ---------- constants */

/* the names of these two are ours */

static s_sound_preferences k_low_quality_sound_preferences = { FALSE, FALSE, 36, 36 };
static s_sound_preferences k_high_quality_sound_preferences = { TRUE, TRUE, 36, 36 };

/* ---------- globals */

static s_sound_preferences g_sound_preferences;
static bool g_sound_preferences_read;

/* ---------- public code */

void read_sound_preferences(s_sound_preferences const **preferences)
{
	if (!g_sound_preferences_read)
	{
		long error_code = ERROR_SUCCESS;
		HKEY key_handle = NULL;
		DWORD disposition = 0;

		if (!shell_command_line_flag_is_set(_shell_command_line_flag_high_quality) && g_system_capabilities.performance_rating < 3.6)
		{
			g_sound_preferences = k_low_quality_sound_preferences;
		}
		else
		{
			g_sound_preferences = k_high_quality_sound_preferences;
		}

		error_code = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Halo 2\\Audio Settings", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE | KEY_QUERY_VALUE, NULL, &key_handle, &disposition);

		if (error_code != ERROR_SUCCESS)
		{
			error(_error_silent, "failed to open audio settings registry key for writing: 0x%x", error_code);
			return;
		}

		if (disposition == REG_OPENED_EXISTING_KEY)
		{
			DWORD data_type = REG_DWORD;
			DWORD data_length = sizeof(DWORD);

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegQueryValueExA(key_handle, "ReverbEnable", NULL, &data_type, (BYTE *)&g_sound_preferences.reverb_enable, &data_length);
			}

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegQueryValueExA(key_handle, "LowPassEnable", NULL, &data_type, (BYTE *)&g_sound_preferences.low_pass_enable, &data_length);
			}

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegQueryValueExA(key_handle, "MonoCount", NULL, &data_type, (BYTE *)&g_sound_preferences.mono_count, &data_length);
			}

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegQueryValueExA(key_handle, "StereoCount", NULL, &data_type, (BYTE *)&g_sound_preferences.stereo_count, &data_length);
			}

			if (error_code != ERROR_SUCCESS)
			{
				disposition = REG_CREATED_NEW_KEY;
			}
		}

		if (disposition == REG_CREATED_NEW_KEY)
		{
			error_code = RegSetValueExA(key_handle, "ReverbEnable", 0, REG_DWORD, (BYTE const *)&g_sound_preferences.reverb_enable, sizeof(DWORD));

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegSetValueExA(key_handle, "LowPassEnable", 0, REG_DWORD, (BYTE const *)&g_sound_preferences.low_pass_enable, sizeof(DWORD));
			}

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegSetValueExA(key_handle, "MonoCount", 0, REG_DWORD, (BYTE const *)&g_sound_preferences.mono_count, sizeof(DWORD));
			}

			if (error_code == ERROR_SUCCESS)
			{
				error_code = RegSetValueExA(key_handle, "StereoCount", 0, REG_DWORD, (BYTE const *)&g_sound_preferences.stereo_count, sizeof(DWORD));
			}

			if (error_code != ERROR_SUCCESS)
			{
				/* the original prints the disposition, not the error */
				error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
			}
		}

		RegCloseKey(key_handle);
		g_sound_preferences_read = true;
	}

	*preferences = &g_sound_preferences;
}

void write_sound_preferences(void)
{
}
