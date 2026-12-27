/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_environment_definitions.h"

/* ---------- globals */

sound_environment const default_sound_environment =
{
	0,
	0,
	0,
	0.0f,
	0.0f,
	0.0f,
	1.0f,
	0.5f,
	0.0f,
	0.02f,
	0.0f,
	0.04f,
	1.0f,
	1.0f,
	5000.0f
};

#ifdef TAG_BUILD

/* ---------- prototypes */

static unsigned char sound_enviroment_postprocess(long tag_index, sound_environment *environment, unsigned char for_editing);

/* ---------- definitions */

TAG_REFERENCE_DEFINITION(global_sound_environment_reference, SOUND_ENVIRONMENT_DEFINITION_TAG);

TAG_GROUP_FULL(sound_environment, SOUND_ENVIRONMENT_DEFINITION_TAG, SOUND_ENVIRONMENT_DEFINITION_VERSION, sizeof(sound_environment), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, sound_enviroment_postprocess, NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_short_integer, "priority#when multiple listeners are in different sound environments in split screen, the combined environment will be the one with the highest priority." },
	FIELD_PAD(2),
	FIELD_CUSTOM('horz'),
	{ _field_real_fraction, "room intensity#intensity of the room effect", NULL, 'auds' },
	{ _field_real_fraction, "room intensity hf#intensity of the room effect above the reference high frequency", NULL, 'auds' },
	{ _field_real, "room rolloff (0 to 10)#how quickly the room effect rolls off, from 0.0 to 10.0", NULL, 'auds' },
	{ _field_real, "decay time (.1 to 20):seconds", NULL, 'auds' },
	{ _field_real, "decay hf ratio (.1 to 2)", NULL, 'auds' },
	{ _field_real_fraction, "reflections intensity", NULL, 'auds' },
	{ _field_real, "reflections delay (0 to .3):seconds", NULL, 'auds' },
	{ _field_real_fraction, "reverb intensity", NULL, 'auds' },
	{ _field_real, "reverb delay (0 to .1):seconds", NULL, 'auds' },
	{ _field_real, "diffusion", NULL, 'auds' },
	{ _field_real, "density", NULL, 'auds' },
	{ _field_real, "hf reference(20 to 20,000):Hz#for hf values, what frequency defines hf, from 20 to 20,000", NULL, 'auds' },
	FIELD_CUSTOM('lynd'),
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

/* ---------- private code */

static unsigned char sound_enviroment_postprocess(long tag_index, sound_environment *environment, unsigned char for_editing)
{
	if (!for_editing)
	{
		environment->room_intensity = PIN(environment->room_intensity, 0.0f, 1.0f);
		environment->room_intensity_hf = PIN(environment->room_intensity_hf, 0.0f, 1.0f);
		environment->room_rolloff_factor = PIN(environment->room_rolloff_factor, 0.0f, 10.0f);
		environment->decay_time = PIN(environment->decay_time, 0.1f, 20.0f);
		environment->decay_hf_ratio = PIN(environment->decay_hf_ratio, 0.1f, 2.0f);
		environment->reflections_intensity = PIN(environment->reflections_intensity, 0.0f, 1.0f);
		environment->reflections_delay = PIN(environment->reflections_delay, 0.0f, 0.3f);
		environment->reverb_intensity = PIN(environment->reverb_intensity, 0.0f, 1.0f);
		environment->reverb_delay = PIN(environment->reverb_delay, 0.0f, 0.1f);
		environment->diffusion = PIN(environment->diffusion, 0.0f, 1.0f);
		environment->density = PIN(environment->density, 0.0f, 1.0f);
		environment->hf_reference = PIN(environment->hf_reference, 20.0f, 20000.0f);
	}

	return true;
}

#endif
