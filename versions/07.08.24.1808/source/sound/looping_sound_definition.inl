/* ---------- constants */

#define LOOPING_SOUND_DEFINITION_INL "e:\\h2v\\main\\source\\sound\\looping_sound_definition.inl"

/* ---------- types */

struct looping_sound_definition_v1
{
	unsigned long flags;
	real zero_detail_sound_period;
	long unused0[2];
	real one_detail_sound_period;
	long unused1[2];
	long unused2[4];
	tag_reference continuous_damage_effect;
	tag_block tracks;
	tag_block details;
};

/* ---------- prototypes */

static bool load_old_looping_sound_definition(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

TAG_FLAGS(looping_sound_flags, NUMBER_OF_LOOPING_SOUND_FLAGS)
{
	"deafening to AIs#when used as a background stereo track, causes nearby AIs to be unable to hear",
	"not a loop#this is a collection of permutations strung together that should play once then stop.",
	"stops music#all other music loops will stop when this one starts.",
	"always spatialize#always play as 3d sound, even in first person",
	"synchronize playback#synchronizes playback with other looping sounds attached to the owner of this sound",
	"synchronize tracks",
	"fake spatialization with distance",
	"combine all 3d playback"
};

static TAG_REFERENCE_DEFINITION(continuous_damage_effect_reference, NONE);

static tag_field looping_sound_fields_v1[] =
{
	{ _field_long_flags, "flags", &looping_sound_flags },
	FIELD_EXPLANATION("when scale is ZERO", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the value specified below. (0 values are ignored.)"),
	{ _field_real, "detail sound period" },
	FIELD_PAD(8),
	FIELD_EXPLANATION("when scale is ONE", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the value specified below. (0 values are ignored.)"),
	{ _field_real, "detail sound period" },
	FIELD_PAD(8),
	FIELD_PAD(16),
	{ _field_tag_reference, "continuous damage effect", &continuous_damage_effect_reference },
	{ _field_block, "tracks#tracks play in parallel and loop continuously for the duration of the looping sound.", &looping_sound_track_block },
	{ _field_block, "detail sounds#detail sounds play at random throughout the duration of the looping sound.", &looping_sound_detail_block },
	FIELD_TERMINATOR
};

static tag_field looping_sound_fields_v2[] =
{
	{ _field_long_flags, "flags", &looping_sound_flags },
	{ _field_real, "marty's music time: seconds" },
	{ _field_real, "" },
	FIELD_PAD(8),
	{ _field_tag_reference, "", &continuous_damage_effect_reference },
	{ _field_block, "tracks#tracks play in parallel and loop continuously for the duration of the looping sound.", &looping_sound_track_block },
	{ _field_block, "detail sounds#detail sounds play at random throughout the duration of the looping sound.", &looping_sound_detail_block },
	FIELD_TERMINATOR
};

static tag_field_set looping_sound_field_sets[] =
{
	TAG_FIELD_SET(looping_sound_fields_v1, 0, load_old_looping_sound_definition, sizeof(struct looping_sound_definition_v1)),
	TAG_FIELD_SET(looping_sound_fields_v2, 0, load_gain_and_pitch_fields, sizeof(struct looping_sound_definition)),
	TAG_FIELD_SET(looping_sound_fields_v2, 0, NULL, sizeof(struct looping_sound_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_looping_block, "sound_looping", 1, looping_sound_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(sound_looping, LOOPING_SOUND_DEFINITION_TAG, 3, FLAG(_tag_group_can_be_reloaded_bit), NONE, looping_sound_definition_postprocess, sound_looping_block);

/* ---------- private code */

static bool load_old_looping_sound_definition(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(LOOPING_SOUND_DEFINITION_INL, 111, old_count==new_count);

	if (version != 0)
	{
		match_assert(LOOPING_SOUND_DEFINITION_INL, 116, 0);
		return false;
	}

	if (old_element_size != sizeof(looping_sound_definition_v1))
	{
		match_assert(LOOPING_SOUND_DEFINITION_INL, 123, 0);
		return false;
	}

	if (new_element_size != sizeof(looping_sound_definition))
	{
		match_assert(LOOPING_SOUND_DEFINITION_INL, 130, 0);
		return false;
	}

	match_assert(LOOPING_SOUND_DEFINITION_INL, 134, new_count==1);

	looping_sound_definition_v1 *old_definition = (looping_sound_definition_v1 *)old_elements;
	looping_sound_definition *new_definition = (looping_sound_definition *)new_elements;

	new_definition->flags = old_definition->flags;
	new_definition->music_play_time = 0.0f;
	reassign_tag_reference_and_memory(&new_definition->continuous_damage_effect, &old_definition->continuous_damage_effect);
	new_definition->tracks = old_definition->tracks;
	convert_gain_and_pitch_fields(new_fields, new_elements, new_element_size);

	return true;
}
