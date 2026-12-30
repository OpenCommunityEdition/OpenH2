#pragma once

/* ---------- headers */

#include "cseries/profile.h"
#include "saved_games/game_variant.h"
#include "game/game_engine_util.h"
#include "saved_games/player_profile.h"

/* ---------- test services */

static profile_section *blocking_section;
static bool blocking_io;

void profile_attribute_enter_private(long system, long subsystem)
{
	CHECK(!blocking_io && system == _profile_system_frame && subsystem == _profile_frame_subsystem_blocking_io);
	blocking_io = true;
}

void profile_attribute_exit_private(long system, long subsystem)
{
	CHECK(blocking_io && !blocking_section && system == _profile_system_frame && subsystem == _profile_frame_subsystem_blocking_io);
	blocking_io = false;
}

void profile_enter_private(profile_section *section)
{
	CHECK(blocking_io && !blocking_section && section);
	blocking_section = section;
}

void profile_exit_private(profile_section *section)
{
	CHECK(blocking_io && blocking_section == section);
	blocking_section = NULL;
}

static bool allow_sound_idle;
void sound_idle(void) { CHECK(allow_sound_idle && blocking_io); }

/* Opening preferences or the cache must not resolve a profile or load a game variant. */
bool player_profile_get_by_name(wchar_t const *, s_player_profile *, long *) { abort(); }
bool game_variant_get_by_name(wchar_t const *, s_game_variant *, long *) { abort(); }
s_game_variant *build_default_game_variant(s_game_variant *, e_game_variant_type) { abort(); }
bool game_engine_variant_is_valid(s_game_variant const *) { abort(); }
