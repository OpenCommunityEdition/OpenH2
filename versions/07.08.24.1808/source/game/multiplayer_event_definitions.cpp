/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "game/game_engine_events.h"
#include "game/multiplayer_event_definitions.h"
#include "tag_files/tag_group_access.h"
#include "tag_files/tag_groups.h"

/* The name of this file is inferred. */

/* ---------- prototypes */

static bool game_engine_general_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_general_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_flavor_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_flavor_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_slayer_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_slayer_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_ctf_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_ctf_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_assault_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_assault_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_oddball_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_oddball_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_king_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_king_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_juggernaut_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_juggernaut_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static bool game_engine_territories_event_postprocess(long tag_index, void *element, bool for_editing);
static wchar_t *game_engine_territories_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);

/* ---------- globals */

extern tag_reference_definition global_sound_reference;

TAG_FLAGS(multiplayer_event_response_flags, 1)
{
	"quantity message"
};

/* nothing uses it; its name is a guess */
TAG_ENUM(game_engine_event_type_enum, 11)
{
	"general",
	"flavor",
	"slayer",
	"ctf",
	"oddball",
	"unused",
	"king",
	"unused",
	"juggernaut",
	"territories",
	"assault"
};

TAG_ENUM(game_engine_general_event_enum, 49)
{
	"kill",
	"suicide",
	"kill teammate",
	"victory",
	"team victory",
	"unused1",
	"unused2",
	"1 min to win",
	"team 1 min to win",
	"30 secs to win",
	"team 30 secs to win",
	"player quit",
	"player joined",
	"killed by unknown",
	"30 minutes left",
	"15 minutes left",
	"5 minutes left",
	"1 minute left",
	"time expired",
	"game over",
	"respawn tick",
	"last respawn tick",
	"teleporter used",
	"player changed team",
	"player rejoined",
	"gained lead",
	"gained team lead",
	"lost lead",
	"lost team lead",
	"tied leader",
	"tied team leader",
	"round over",
	"30 seconds left",
	"10 seconds left",
	"kill (falling)",
	"kill (collision)",
	"kill (melee)",
	"sudden death",
	"player booted player",
	"kill (flag carrier)",
	"kill (bomb carrier)",
	"kill (sticky grenade)",
	"kill (sniper)",
	"kill (st. melee)",
	"boarded vehicle",
	"start team noti.",
	"telefrag",
	"10 secs to win",
	"team 10 secs to win"
};

TAG_ENUM(game_engine_flavor_event_enum, 13)
{
	"double kill",
	"triple kill",
	"killtacular",
	"killing spree",
	"running riot",
	"well placed kill",
	"broke killing spree",
	"kill frenzy",
	"killtrocity",
	"killimajaro",
	"15 in a row",
	"20 in a row",
	"25 in a row"
};

TAG_ENUM(game_engine_slayer_event_enum, 2)
{
	"game start",
	"new target"
};

TAG_ENUM(game_engine_ctf_event_enum, 14)
{
	"game start",
	"flag taken",
	"flag dropped",
	"flag returned by player",
	"flag returned by timeout",
	"flag captured",
	"flag new defensive team",
	"flag return faliure",
	"side switch tick",
	"side switch final tick",
	"side switch 30 seconds",
	"side switch 10 seconds",
	"flag contested",
	"flag capture faliure"
};

TAG_ENUM(game_engine_assault_event_enum, 17)
{
	"game start",
	"bomb taken",
	"bomb dropped",
	"bomb returned by player",
	"bomb returned by timeout",
	"bomb captured",
	"bomb new defensive team",
	"bomb return faliure",
	"side switch tick",
	"side switch final tick",
	"side switch 30 seconds",
	"side switch 10 seconds",
	"bomb returned by defusing",
	"bomb placed on enemy post",
	"bomb arming started",
	"bomb arming completed",
	"bomb contested"
};

TAG_ENUM(game_engine_oddball_event_enum, 6)
{
	"game start",
	"ball spawned",
	"ball picked up",
	"ball dropped",
	"ball reset",
	"ball tick"
};

TAG_ENUM(game_engine_king_event_enum, 7)
{
	"game start",
	"hill controlled",
	"hill contested",
	"hill tick",
	"hill move",
	"hill controlled team",
	"hill contested team"
};

TAG_ENUM(game_engine_juggernaut_event_enum, 3)
{
	"game start",
	"new juggernaut",
	"juggernaut killed"
};

TAG_ENUM(game_engine_territories_event_enum, 7)
{
	"game start",
	"territory control gained",
	"territory contest lost",
	"all territories cntrld",
	"team territory ctrl gained",
	"team territory ctrl lost",
	"team all territories cntrld"
};

TAG_ENUM(multiplayer_event_audience_enum, 5)
{
	"cause player",
	"cause team",
	"effect player",
	"effect team",
	"all"
};

TAG_ENUM(multiplayer_event_input_enum, 5)
{
	"NONE",
	"cause player",
	"cause team",
	"effect player",
	"effect team"
};

TAG_FLAGS(sound_response_definition_sound_flags, 1)
{
	"announcer sound"
};

static tag_field sound_response_extra_sounds_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field sound_response_extra_sounds_fields_v2[] =
{
	{ _field_tag_reference, "japanese sound", &global_sound_reference },
	{ _field_tag_reference, "german sound", &global_sound_reference },
	{ _field_tag_reference, "french sound", &global_sound_reference },
	{ _field_tag_reference, "spanish sound", &global_sound_reference },
	{ _field_tag_reference, "italian sound", &global_sound_reference },
	{ _field_tag_reference, "korean sound", &global_sound_reference },
	{ _field_tag_reference, "chinese sound", &global_sound_reference },
	{ _field_tag_reference, "portuguese sound", &global_sound_reference },
	FIELD_TERMINATOR
};

static tag_field_set sound_response_extra_sounds_struct_block_field_sets[] =
{
	TAG_FIELD_SET(sound_response_extra_sounds_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(sound_response_extra_sounds_fields_v2, 0, NULL, sizeof(struct tag_reference)*(k_language_count - 1))
};

static TAG_BLOCK_WITH_FIELD_SETS(sound_response_extra_sounds_struct_block, "sound_response_extra_sounds_struct", 1, sound_response_extra_sounds_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition sound_response_extra_sounds_struct = { "sound_response_extra_sounds_struct", 'masd', "", &sound_response_extra_sounds_struct_block };

TAG_BLOCK(sound_response_definition_block, 10, sizeof(s_multiplayer_event_sound_response_definition), NULL, NULL, NULL)
{
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "english sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	{ _field_real, "probability" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_general_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_general_event_postprocess, game_engine_general_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_general_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_flavor_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_flavor_event_postprocess, game_engine_flavor_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_flavor_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_slayer_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_slayer_event_postprocess, game_engine_slayer_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_slayer_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_ctf_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_ctf_event_postprocess, game_engine_ctf_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_ctf_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_assault_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_assault_event_postprocess, game_engine_assault_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_assault_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_oddball_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_oddball_event_postprocess, game_engine_oddball_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_oddball_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_king_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_king_event_postprocess, game_engine_king_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_king_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_juggernaut_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_juggernaut_event_postprocess, game_engine_juggernaut_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_juggernaut_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(game_engine_territories_event_block, k_maximum_game_engine_event_responses_per_type, sizeof(struct s_multiplayer_event_response_definition), game_engine_territories_event_postprocess, game_engine_territories_event_format, NULL)
{
	{ _field_word_flags, "flags", &multiplayer_event_response_flags },
	FIELD_PAD(2),
	{ _field_enum, "event^", &game_engine_territories_event_enum },
	{ _field_enum, "audience^", &multiplayer_event_audience_enum },
	FIELD_PAD(2),
	FIELD_PAD(2),
	{ _field_string_id, "display string" },
	{ _field_enum, "required field", &multiplayer_event_input_enum },
	{ _field_enum, "excluded audience", &multiplayer_event_input_enum },
	{ _field_string_id, "primary string" },
	{ _field_long_integer, "primary string duration:seconds" },
	{ _field_string_id, "plural display string" },
	FIELD_PAD(28),
	{ _field_real, "sound delay (announcer only)" },
	{ _field_word_flags, "sound flags", &sound_response_definition_sound_flags },
	FIELD_PAD(2),
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_struct, "extra sounds", &sound_response_extra_sounds_struct },
	FIELD_PAD(4),
	FIELD_PAD(16),
	{ _field_block, "sound permutations", &sound_response_definition_block },
	FIELD_TERMINATOR
};

/* ---------- code */

static bool game_engine_general_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_general;
	}

	return true;
}

static wchar_t *game_engine_general_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_general_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_flavor_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_flavor;
	}

	return true;
}

static wchar_t *game_engine_flavor_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_flavor_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_slayer_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_slayer;
	}

	return true;
}

static wchar_t *game_engine_slayer_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_slayer_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_ctf_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_ctf;
	}

	return true;
}

static wchar_t *game_engine_ctf_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_ctf_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_assault_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_assault;
	}

	return true;
}

static wchar_t *game_engine_assault_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_assault_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_oddball_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_oddball;
	}

	return true;
}

static wchar_t *game_engine_oddball_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_oddball_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_king_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_king;
	}

	return true;
}

static wchar_t *game_engine_king_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_king_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_juggernaut_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_juggernaut;
	}

	return true;
}

static wchar_t *game_engine_juggernaut_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_juggernaut_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}

static bool game_engine_territories_event_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		((s_multiplayer_event_response_definition *)element)->event_type = _game_engine_event_type_territories;
	}

	return true;
}

static wchar_t *game_engine_territories_event_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_multiplayer_event_response_definition const *response = (s_multiplayer_event_response_definition const *)tag_block_get_address(block) + element_index;

	csnzprintf(string, string_size, L"%s : %s", c_string_resource(game_engine_territories_event_enum_strings[response->event]), c_string_resource(multiplayer_event_audience_enum_strings[response->audience]));

	return string;
}
