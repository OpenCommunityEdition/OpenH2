/* ---------- constants */

#define LOOPING_SOUND_TRACK_DEFINITION_INL "e:\\h2v\\main\\source\\sound\\looping_sound_track_definition.inl"

/* ---------- types */

struct looping_sound_track_v1
{
	unsigned long flags;
	real gain;
	real fade_in_duration;
	real fade_out_duration;
	long unused0[8];
	tag_reference start_sound;
	tag_reference loop_sound;
	tag_reference stop_sound;
	long unused1[8];
	tag_reference alternate_loop_sound;
	tag_reference alternate_stop_sound;
};

/* ---------- prototypes */

static bool load_old_looping_sound_track(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

TAG_FLAGS(looping_sound_track_flags, NUMBER_OF_LOOPING_SOUND_TRACK_FLAGS)
{
	"fade in at start#the loop sound should fade in while the start sound is playing.",
	"fade out at stop#the loop sound should fade out while the stop sound is playing.",
	"crossfade alt loop#when the sound changes to the alternate version,  .",
	"master surround sound track",
	"fade out at alt stop"
};

static tag_field looping_sound_track_fields_v1[] =
{
	{ _field_long_flags, "flags", &looping_sound_track_flags },
	{ _field_real, "gain:dB" },
	{ _field_real, "fade in duration:seconds" },
	{ _field_real, "fade out duration:seconds" },
	FIELD_PAD(32),
	{ _field_tag_reference, "start", &global_sound_reference },
	{ _field_tag_reference, "loop^", &global_sound_reference },
	{ _field_tag_reference, "end", &global_sound_reference },
	FIELD_PAD(32),
	{ _field_tag_reference, "alternate loop", &global_sound_reference },
	{ _field_tag_reference, "alternate end", &global_sound_reference },
	FIELD_TERMINATOR
};

static tag_field looping_sound_track_fields_v2[] =
{
	{ _field_string_id, "name^" },
	{ _field_long_flags, "flags", &looping_sound_track_flags },
	{ _field_real, "gain:dB", NULL, '+dB+' },
	{ _field_real, "fade in duration:seconds" },
	{ _field_real, "fade out duration:seconds" },
	{ _field_tag_reference, "in", &global_sound_reference },
	{ _field_tag_reference, "loop", &global_sound_reference },
	{ _field_tag_reference, "out", &global_sound_reference },
	{ _field_tag_reference, "alt loop", &global_sound_reference },
	{ _field_tag_reference, "alt out", &global_sound_reference },
	FIELD_USELESS_PAD(12),
	{ _field_enum, "output effect", &sound_output_effect_enum },
	FIELD_PAD(2),
	{ _field_tag_reference, "alt trans in", &global_sound_reference },
	{ _field_tag_reference, "alt trans out", &global_sound_reference },
	{ _field_real, "alt crossfade duration:seconds" },
	{ _field_real, "alt fade out duration:seconds" },
	FIELD_TERMINATOR
};

static tag_field_set looping_sound_track_field_sets[] =
{
	TAG_FIELD_SET(looping_sound_track_fields_v1, 0, load_old_looping_sound_track, sizeof(struct looping_sound_track_v1)),
	TAG_FIELD_SET(looping_sound_track_fields_v2, 0, NULL, sizeof(struct looping_sound_track))
};

static TAG_BLOCK_WITH_FIELD_SETS(looping_sound_track_block, "looping_sound_track_block", MAXIMUM_TRACKS_PER_LOOPING_SOUND, looping_sound_track_field_sets, looping_sound_track_postprocess, NULL, NULL, NULL);

/* ---------- private code */

static bool load_old_looping_sound_track(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(LOOPING_SOUND_TRACK_DEFINITION_INL, 116, old_count==new_count);

	if (version != 0)
	{
		match_assert(LOOPING_SOUND_TRACK_DEFINITION_INL, 121, 0);
		return false;
	}

	if (old_element_size != sizeof(looping_sound_track_v1))
	{
		match_assert(LOOPING_SOUND_TRACK_DEFINITION_INL, 128, 0);
		return false;
	}

	if (new_element_size != sizeof(looping_sound_track))
	{
		match_assert(LOOPING_SOUND_TRACK_DEFINITION_INL, 135, 0);
		return false;
	}

	for (long track_index = 0; track_index < new_count; track_index++)
	{
		looping_sound_track_v1 *old_track = &((looping_sound_track_v1 *)old_elements)[track_index];
		looping_sound_track *new_track = &((looping_sound_track *)new_elements)[track_index];

		new_track->name = string_id_new("reimport_me");
		new_track->flags = old_track->flags;
		new_track->gain_db = tag_convert_to_real_decibel(old_track->gain);
		new_track->fade_in_duration = old_track->fade_in_duration;
		new_track->fade_out_duration = old_track->fade_out_duration;
		reassign_tag_reference_and_memory(&new_track->start_sound, &old_track->start_sound);
		reassign_tag_reference_and_memory(&new_track->stop_sound, &old_track->stop_sound);
		reassign_tag_reference_and_memory(&new_track->loop_sound, &old_track->loop_sound);
		reassign_tag_reference_and_memory(&new_track->alternate_loop_sound, &old_track->alternate_loop_sound);
		reassign_tag_reference_and_memory(&new_track->alternate_stop_sound, &old_track->alternate_stop_sound);
	}

	return true;
}
