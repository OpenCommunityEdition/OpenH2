/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_import/sound_import.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_import\\sound_import.cpp"

/* ---------- public code */

unsigned char sound_file_info_get(sound_file_info *info, s_file_reference *file)
{
	unsigned char success = true;

	match_assert(THIS_FILE, 20, info);
	match_assert(THIS_FILE, 21, file);

	if (sound_file_is_aiff(file) && sound_file_aiff_info_get(file, info))
	{
	}
	else if (sound_file_is_wave(file) && sound_file_wave_info_get(file, info))
	{
	}
	else
	{
		success = false;
	}

	return success;
}

unsigned char sound_raw_sample_data_get(s_file_reference *file, sound_file_info const *info, long *size, void *buffer)
{
	unsigned char success = true;

	if (sound_file_is_aiff(file))
	{
		sound_file_aiff_format(info, size, buffer);
		success = sound_file_aiff_raw_data_get(file, size, buffer);
	}
	else if (sound_file_is_wave(file))
	{
		sound_file_wave_format(info, size, buffer);
		success = sound_file_wave_raw_data_get(file, size, buffer);
	}
	else
	{
		success = false;
	}

	return success;
}

unsigned char sound_file_markers_get(s_file_reference *file, array_template<sound_file_marker> *out_markers)
{
	unsigned char success = true;

	if (sound_file_is_aiff(file))
	{
		success = sound_file_aiff_markers_get(file, out_markers);
	}
	else if (sound_file_is_wave(file))
	{
		/* wave files have no markers */
		success = false;
	}
	else
	{
		success = false;
	}

	return success;
}
