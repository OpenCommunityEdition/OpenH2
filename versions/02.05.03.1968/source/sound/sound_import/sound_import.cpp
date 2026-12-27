/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_import\\sound_import.cpp"

/* ---------- public code */

unsigned char sound_file_info_get(sound_file_info *info, file_reference *file)
{
	unsigned char success = true;

	match_assert(THIS_FILE, 18, info);
	match_assert(THIS_FILE, 19, file);

	if (!(sound_file_is_aiff(file) && sound_file_aiff_info_get(file, info))
		&& !(sound_file_is_wave(file) && sound_file_wave_info_get(file, info)))
	{
		success = false;
	}

	return success;
}

unsigned char sound_raw_sample_data_get(file_reference *file, sound_file_info const *info, long *size, void *buffer)
{
	unsigned char success = true;

	if (sound_file_is_aiff(file) && sound_file_aiff_raw_data_get(file, size, buffer))
	{
		sound_file_aiff_format(info, size, buffer);
	}
	else if (sound_file_is_wave(file) && sound_file_wave_raw_data_get(file, size, buffer))
	{
		sound_file_wave_format(info, size, buffer);
	}
	else
	{
		success = false;
	}

	return success;
}
