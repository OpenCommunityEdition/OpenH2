#pragma once

#include "shell/halo_guid.h"

// MCC's campaign and multiplayer levels share this record size and ID field.
// The tail is indexed as signed bytes by levels_get_multiplayer_team_count.
struct s_mcc_level
{
	unsigned short identifier;
	byte unknown02[2];
	s_halo_guid map_id;
	byte unknown14[0x40];
	char scenario_path[256];
	byte unknown154[0x104];
	signed char maximum_teams[16];
};

static_assert(sizeof(s_mcc_level) == 0x268);

bool levels_get_campaign_level(s_halo_guid const &map, s_mcc_level *level);
bool levels_get_multiplayer_level(s_halo_guid const &map, s_mcc_level *level);
