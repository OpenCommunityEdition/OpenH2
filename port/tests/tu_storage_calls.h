#pragma once

/* ---------- headers */

#include "cseries/profile.h"
#include "saved_games/game_variant.h"
#include "game/game_engine_util.h"
#include "interface/user_interface_controller.h"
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
