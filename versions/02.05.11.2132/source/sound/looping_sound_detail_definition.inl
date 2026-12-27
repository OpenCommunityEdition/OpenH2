/* ---------- constants */

#define LOOPING_SOUND_DETAIL_DEFINITION_INL "..\\..\\source\\sound\\looping_sound_detail_definition.inl"

/* ---------- types */

struct old_looping_sound_detail
{
	tag_reference sound;
	real period_lower_bound;
	real period_upper_bound;
	real gain;
	unsigned long flags;
	long unused[12];
	real theta_lower_bound;
	real theta_upper_bound;
	real phi_lower_bound;
	real phi_upper_bound;
	real distance_lower_bound;
	real distance_upper_bound;
};

/* ---------- prototypes */

static bool load_old_looping_sound_detail(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

TAG_FLAGS(looping_sound_detail_flags, NUMBER_OF_LOOPING_SOUND_DETAIL_FLAGS)
{
	"don't play with alternate",
	"don't play without alternate"
};

tag_field looping_sound_detail_fields_v1[] =
{
	{ _field_tag_reference, "sound^", &global_sound_reference },
	FIELD_EXPLANATION("frequency of play", ""),
	{ _field_real_bounds, "random period bounds:seconds#the time between successive playings of this sound will be randomly selected from this range." },
	{ _field_real, "gain:dB", &gain_decibel_definition },
	{ _field_long_flags, "flags", &looping_sound_detail_flags },
	FIELD_PAD(48),
	FIELD_EXPLANATION("random spatialization", "if the sound specified above is not stereo it will be randomly spatialized according to the following constraints. if both lower and upper bounds are zero for any of the following fields, the sound's position will be randomly selected from all possible directions or distances."),
	{ _field_angle_bounds, "yaw bounds:degrees#the sound's position along the horizon will be randomly selected from this range." },
	{ _field_angle_bounds, "pitch bounds:degrees#the sound's position above (positive values) or below (negative values) the horizon will be randomly selected from this range." },
	{ _field_real_bounds, "distance bounds:world units#the sound's distance (from its spatialized looping sound or from the listener if the looping sound is stereo) will be randomly selected from this range." },
	FIELD_TERMINATOR
};

tag_field looping_sound_detail_fields_v2[] =
{
	{ _field_string_id, "name*^" },
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_EXPLANATION("frequency of play", ""),
	{ _field_real_bounds, "random period bounds:seconds#the time between successive playings of this sound will be randomly selected from this range." },
	{ _field_real, "gain:dB", &gain_decibel_definition },
	{ _field_long_flags, "flags", &looping_sound_detail_flags },
	FIELD_EXPLANATION("random spatialization", "if the sound specified above is not stereo it will be randomly spatialized according to the following constraints. if both lower and upper bounds are zero for any of the following fields, the sound's position will be randomly selected from all possible directions or distances."),
	{ _field_angle_bounds, "yaw bounds:degrees#the sound's position along the horizon will be randomly selected from this range." },
	{ _field_angle_bounds, "pitch bounds:degrees#the sound's position above (positive values) or below (negative values) the horizon will be randomly selected from this range." },
	{ _field_real_bounds, "distance bounds:world units#the sound's distance (from its spatialized looping sound or from the listener if the looping sound is stereo) will be randomly selected from this range." },
	FIELD_TERMINATOR
};

static tag_field_set looping_sound_detail_field_sets[] =
{
	TAG_FIELD_SET(looping_sound_detail_fields_v1, 0, load_old_looping_sound_detail, sizeof(old_looping_sound_detail)),
	TAG_FIELD_SET(looping_sound_detail_fields_v2, 0, NULL, sizeof(looping_sound_detail))
};

TAG_BLOCK_WITH_FIELD_SETS(looping_sound_detail_block, "looping_sound_detail_block", MAXIMUM_DETAIL_SOUNDS_PER_LOOPING_SOUND, looping_sound_detail_field_sets, looping_sound_detail_postprocess, NULL, NULL, NULL);

/* ---------- private code */

static bool load_old_looping_sound_detail(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(LOOPING_SOUND_DETAIL_DEFINITION_INL, 97, old_count==new_count);

	if (version != 0)
	{
		match_assert(LOOPING_SOUND_DETAIL_DEFINITION_INL, 102, 0);
		return false;
	}

	if (old_element_size != sizeof(old_looping_sound_detail))
	{
		match_assert(LOOPING_SOUND_DETAIL_DEFINITION_INL, 109, 0);
		return false;
	}

	if (new_element_size != sizeof(looping_sound_detail))
	{
		match_assert(LOOPING_SOUND_DETAIL_DEFINITION_INL, 116, 0);
		return false;
	}

	for (long detail_index = 0; detail_index < new_count; detail_index++)
	{
		looping_sound_detail *new_detail = &((looping_sound_detail *)new_elements)[detail_index];

		new_detail->name = string_id_new("reimport_me");
	}

	return true;
}
