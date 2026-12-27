/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/widgets/stereo_system.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define STEREO_SYSTEM_DEFINITION_TAG 'BooM'

/* ---------- globals */

TAG_GROUP(stereo_system, STEREO_SYSTEM_DEFINITION_TAG, 1, sizeof(struct stereo_system_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_integer, "unused" },
	FIELD_TERMINATOR
};

/* ---------- code */

void stereo_system_initialize(void)
{
}

void stereo_system_initialize_for_new_map(void)
{
}

void stereo_system_dispose_from_old_map(void)
{
}

void stereo_system_dispose(void)
{
}

long stereo_system_new(long stereo_system_definition_index, long object_index)
{
	return NONE;
}

void stereo_system_delete(long stereo_system_index)
{
}

void stereo_system_render(long object_index, long stereo_system_index)
{
}

void stereo_system_update(real dt)
{
}

bool stereo_system_is_playing(void)
{
	return false;
}

wchar_t const *stereo_system_get_soundtrack_name(void)
{
	return NULL;
}

wchar_t const *stereo_system_get_song_name(void)
{
	return NULL;
}

long stereo_system_get_song_index(void)
{
	return NONE;
}

real stereo_system_get_volume(void)
{
	return 0.0f;
}

void stereo_system_set_volume(real volume)
{
}

void stereo_system_increase_volume(void)
{
}

void stereo_system_decrease_volume(void)
{
}

void stereo_system_play(void)
{
}

void stereo_system_pause(void)
{
}

void stereo_system_resume(void)
{
}

void stereo_system_stop(void)
{
}

void stereo_system_next_song(void)
{
}

void stereo_system_previous_song(void)
{
}

void stereo_system_next_soundtrack(void)
{
}

void stereo_system_previous_soundtrack(void)
{
}

void stereo_system_random_song(void)
{
}

void stereo_system_reset(void)
{
}
