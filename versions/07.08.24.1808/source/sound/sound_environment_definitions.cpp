/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
/* ---------- prototypes */

static bool load_sound_environment_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool sound_environment_block_postprocess(long tag_index, void *element, bool for_editing);
#endif

/* ---------- constants */

enum
{
	/* the name is ours; 25 is also the number of the last environment preset of EAX */
	MAXIMUM_SOUND_ENVIRONMENT_PRIORITY = 25
};

/* ---------- globals */

sound_environment const default_sound_environment =
{
	0,
	NONE,
	0,
	-100.0f,
	-100.0f,
	0.0f,
	1.0f,
	1.0f,
	-100.0f,
	0.0f,
	-100.0f,
	0.0f,
	1.0f,
	1.0f,
	5000.0f
};

#ifdef TAG_BUILD
static tag_field sound_environment_definition_fields[] =
{
	FIELD_PAD(4),
	{ _field_short_integer, "priority#when multiple listeners are in different sound environments in split screen, the combined environment will be the one with the highest priority." },
	FIELD_PAD(2),
	{ _field_real, "room intensity:dB#intensity of the room effect", NULL, '+dB+' },
	{ _field_real, "room intensity hf:dB#intensity of the room effect above the reference high frequency", NULL, '+dB+' },
	{ _field_real, "room rolloff (0 to 10)#how quickly the room effect rolls off, from 0.0 to 10.0", NULL, 'auds' },
	{ _field_real, "decay time (.1 to 20):seconds", NULL, 'auds' },
	{ _field_real, "decay hf ratio (.1 to 2)", NULL, 'auds' },
	{ _field_real, "reflections intensity:dB[-100,10]", NULL, '+dB+' },
	{ _field_real, "reflections delay (0 to .3):seconds", NULL, 'auds' },
	{ _field_real, "reverb intensity:dB[-100,20]", NULL, '+dB+' },
	{ _field_real, "reverb delay (0 to .1):seconds", NULL, 'auds' },
	{ _field_real, "diffusion", NULL, 'auds' },
	{ _field_real, "density", NULL, 'auds' },
	{ _field_real, "hf reference(20 to 20,000):Hz#for hf values, what frequency defines hf, from 20 to 20,000", NULL, 'auds' },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static tag_field_set sound_environment_block_field_sets[] =
{
	TAG_FIELD_SET(sound_environment_definition_fields, 0, load_sound_environment_v1, sizeof(sound_environment)),
	TAG_FIELD_SET(sound_environment_definition_fields, 0, NULL, sizeof(sound_environment))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_environment_block, "sound_environment", 1, sound_environment_block_field_sets, sound_environment_block_postprocess, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(sound_environment, SOUND_ENVIRONMENT_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, sound_environment_block);
#endif

/* ---------- public code */

#ifdef TAG_BUILD
static bool load_sound_environment_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = load_gain_and_pitch_fields(version, old_fields, old_count, old_element_size, old_elements, new_fields, new_count, new_element_size, new_elements);

	if (success)
	{
		sound_environment *environment = (sound_environment *)new_elements;

		environment->reflections_intensity_db += convert_real_to_decibels_direct(10.0f);
		environment->reverb_intensity_db += convert_real_to_decibels_direct(20.0f);
	}

	return success;
}
#endif

void fix_sound_environment(sound_environment *environment)
{
	environment->room_intensity_db = _tmpl_PIN(environment->room_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(0.0f));
	environment->room_intensity_hf_db = _tmpl_PIN(environment->room_intensity_hf_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(0.0f));
	environment->room_rolloff_factor = PIN(environment->room_rolloff_factor, 0.0f, 10.0f);
	environment->decay_time = PIN(environment->decay_time, 0.1f, 20.0f);
	environment->decay_hf_ratio = PIN(environment->decay_hf_ratio, 0.1f, 2.0f);
	environment->reflections_intensity_db = _tmpl_PIN(environment->reflections_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(10.0f));
	environment->reflections_delay = PIN(environment->reflections_delay, 0.0f, 0.3f);
	environment->reverb_intensity_db = _tmpl_PIN(environment->reverb_intensity_db, convert_real_to_decibels_direct(-100.0f), convert_real_to_decibels_direct(20.0f));
	environment->reverb_delay = PIN(environment->reverb_delay, 0.0f, 0.1f);
	environment->diffusion = PIN(environment->diffusion, 0.0f, 1.0f);
	environment->density = PIN(environment->density, 0.0f, 1.0f);
	environment->hf_reference = PIN(environment->hf_reference, 20.0f, 20000.0f);
	environment->priority = PIN(environment->priority, NONE, MAXIMUM_SOUND_ENVIRONMENT_PRIORITY);
}

#ifdef TAG_BUILD
static bool sound_environment_block_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		fix_sound_environment((sound_environment *)element);
	}

	return true;
}
#endif
