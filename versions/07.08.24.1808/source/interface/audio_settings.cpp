/* No assertion names this file: its name and those of its functions and variables are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "interface/audio_settings.h"
#include "sound/sound_dsound_xbox.h"
#include <windows.h>

/* ---------- constants */

enum
{
	k_audio_setting_count = 2
};

/* ---------- types */

struct s_audio_settings
{
	byte volume;
	byte speaker_configuration;
};

/* how a setting is kept in the registry */
struct s_audio_setting
{
	char name[16];
	unsigned long type;
	unsigned long size;
	void *value;
	void (*set)(void const *value);
};

/* ---------- prototypes */

static void audio_settings_set_volume(void const *value);
static void audio_settings_set_speaker_configuration(void const *value);

/* ---------- globals */

static s_audio_settings g_audio_settings;

/* The original writes four bytes from each of these although a setting has only one. */
static s_audio_setting g_audio_setting_table[k_audio_setting_count] =
{
	{ "Volume", REG_DWORD, sizeof(long), &g_audio_settings.volume, audio_settings_set_volume },
	{ "SpeakerConfig", REG_DWORD, sizeof(long), &g_audio_settings.speaker_configuration, audio_settings_set_speaker_configuration }
};

/* ---------- public code */

void audio_settings_read(void)
{
	HKEY key_handle = NULL;
	DWORD data_type = 0;
	DWORD data_length = 0;
	DWORD disposition = 0;
	long value;
	long error_code = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Halo 2\\Audio Settings", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE | KEY_QUERY_VALUE, NULL, &key_handle, &disposition);

	if (error_code != ERROR_SUCCESS)
	{
		error(_error_silent, "failed to open audio settings registry key for writing: 0x%x", error_code);
		return;
	}

	if (disposition == REG_CREATED_NEW_KEY)
	{
		csmemset(&g_audio_settings, 0, sizeof(g_audio_settings));

		for (long index = 0; index < k_audio_setting_count; index++)
		{
			if (RegSetValueExA(key_handle, g_audio_setting_table[index].name, 0, REG_DWORD, (BYTE const *)g_audio_setting_table[index].value, g_audio_setting_table[index].size) != ERROR_SUCCESS)
			{
				RegCloseKey(key_handle);
				error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
				return;
			}

			if (g_audio_setting_table[index].set != NULL)
			{
				g_audio_setting_table[index].set(g_audio_setting_table[index].value);
			}
		}

		RegCloseKey(key_handle);
	}
	else if (disposition == REG_OPENED_EXISTING_KEY)
	{
		for (long index = 0; index < k_audio_setting_count; index++)
		{
			s_audio_setting *setting = &g_audio_setting_table[index];

			data_length = setting->size;
			data_type = REG_DWORD;

			if (RegQueryValueExA(key_handle, setting->name, NULL, &data_type, (BYTE *)&value, &data_length) == ERROR_SUCCESS &&
				data_type == REG_DWORD &&
				data_length == setting->size)
			{
				if (setting->set != NULL)
				{
					setting->set(&value);
				}
			}
			else
			{
				csmemset(&g_audio_settings, 0, sizeof(g_audio_settings));

				if (RegSetValueExA(key_handle, setting->name, 0, REG_DWORD, (BYTE const *)setting->value, setting->size) != ERROR_SUCCESS)
				{
					RegCloseKey(key_handle);
					error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
					return;
				}
			}
		}

		RegCloseKey(key_handle);
	}
	else
	{
		RegCloseKey(key_handle);
		error(_error_silent, "unknown error openeing video settings registry key: 0x%x", disposition);
		csmemset(&g_audio_settings, 0, sizeof(g_audio_settings));
	}
}

void audio_settings_write(void)
{
	HKEY key_handle = NULL;
	DWORD disposition = 0;
	long error_code = RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Halo 2\\Audio Settings", 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL, &key_handle, &disposition);

	if (error_code != ERROR_SUCCESS)
	{
		error(_error_silent, "failed to open video settings registry key for writing: 0x%x", error_code);
		return;
	}

	g_audio_settings.volume = platform_sound_get_volume();
	g_audio_settings.speaker_configuration = platform_sound_get_speaker_configuration();

	for (long index = 0; index < k_audio_setting_count; index++)
	{
		s_audio_setting *setting = &g_audio_setting_table[index];

		if (RegSetValueExA(key_handle, setting->name, 0, REG_DWORD, (BYTE const *)setting->value, setting->size) != ERROR_SUCCESS)
		{
			RegCloseKey(key_handle);
			error(_error_silent, "error writing video settings registry key: 0x%x", disposition);
			return;
		}
	}

	RegCloseKey(key_handle);
}

/* ---------- private code */

static void audio_settings_set_volume(void const *value)
{
	long volume = *(long const *)value;

	g_audio_settings.volume = (byte)volume;
	platform_sound_set_volume((byte)volume);
}

static void audio_settings_set_speaker_configuration(void const *value)
{
	long speaker_configuration = *(long const *)value;

	g_audio_settings.speaker_configuration = (byte)speaker_configuration;
	platform_sound_set_speaker_configuration((byte)speaker_configuration);
}
