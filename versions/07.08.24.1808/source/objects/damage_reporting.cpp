/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/damage_reporting.h"
#include "tag_files/tag_groups.h"
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\objects\\damage_reporting.cpp"

#ifdef TAG_BUILD

/* ---------- globals */

GLOBAL_TAG_ENUM(damage_reporting_type_enum, k_damage_reporting_type_count)
{
	"teh guardians!!1!!1!",
	"falling damage",
	"generic collision damage",
	"generic melee damage",
	"generic explosion",
	"magnum pistol",
	"plasma pistol",
	"needler",
	"smg",
	"plasma rifle",
	"battle rifle",
	"carbine",
	"shotgun",
	"sniper rifle",
	"beam rifle",
	"rocket launcher",
	"flak cannon",
	"brute shot",
	"disintegrator",
	"brute plasma rifle",
	"energy sword",
	"frag grenade",
	"plasma grenade",
	"flag melee damage",
	"bomb melee damage",
	"bomb explosion damage",
	"ball melee damage",
	"human turret",
	"plasma turret",
	"banshee",
	"ghost",
	"mongoose",
	"scorpion",
	"spectre driver",
	"spectre gunner",
	"warthog driver",
	"warthog gunner",
	"wraith",
	"tank",
	"sentinel beam",
	"sentinel rpg",
	"teleporter"
};

#endif // TAG_BUILD

/* ---------- public code */

void damage_reporting_get_description(byte damage_reporting_info, char *buffer, long buffer_size)
{
	s_damage_reporting_info temp_info;
	temp_info.info = damage_reporting_info;

	char const *type_names[k_damage_reporting_type_count] =
	{
		"teh guardians!!1!!1!",
		"falling damage",
		"generic collision damage",
		"generic melee damage",
		"generic explosion",
		"magnum pistol",
		"plasma pistol",
		"needler",
		"smg",
		"plasma rifle",
		"battle rifle",
		"carbine",
		"shotgun",
		"sniper rifle",
		"beam rifle",
		"rocket launcher",
		"flak cannon",
		"brute shot",
		"disintegrator",
		"brute plasma rifle",
		"energy sword",
		"frag grenade",
		"plasma grenade",
		"flag melee damage",
		"bomb melee damage",
		"bomb explosion damage",
		"ball melee damage",
		"human turret",
		"plasma turret",
		"banshee",
		"ghost",
		"mongoose",
		"scorpion",
		"spectre driver",
		"spectre gunner",
		"warthog driver",
		"warthog gunner",
		"wraith",
		"tank",
		"sentinel beam",
		"sentinel rpg",
		"teleporter"
	};
	char const *modifier_names[k_damage_reporting_modifier_count] =
	{
		"",
		" (headshot)",
		" (silent melee or attached damage)",
		" (collision damage)"
	};

	match_assert(THIS_FILE, 172, temp_info.type>=0 && temp_info.type<k_damage_reporting_type_count);
	match_assert(THIS_FILE, 173, temp_info.modifier>=0 && temp_info.modifier<k_damage_reporting_modifier_count);

	_snprintf_s(buffer, buffer_size, _TRUNCATE, "%s %s", type_names[temp_info.type], modifier_names[temp_info.modifier]);
}
