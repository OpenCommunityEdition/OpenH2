/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\main\\levels.cpp"

/* ---------- prototypes */

static char const *level_number_to_path(long level_number, long level_count, char const **map_paths);
static long level_name_to_level_number(char const *map_name, long level_count, char const **map_paths);
static char const *level_path_to_level_name(char const *map_path);

/* ---------- globals */

static char const *campaign_map_paths[] =
{
	"scenarios\\test\\ai_test\\ai_test",
	"scenarios\\solo\\spacestation\\spacestation",
	"scenarios\\solo\\covenantship\\covenantship",
	"scenarios\\solo\\earthcity\\earthcity_e3\\earthcity_e3",
	"scenarios\\solo\\alphagasgiant\\alphagasgiant",
	"scenarios\\solo\\alphamoon\\alphamoon",
	"scenarios\\solo\\deltatemple\\deltatemple",
	"scenarios\\solo\\deltaescape\\deltaescape",
	"scenarios\\solo\\sentinelhq\\sentinelhq",
	"scenarios\\solo\\sentinelfortress\\sentinelfortress",
	"scenarios\\solo\\floodhive\\floodhive",
	"scenarios\\solo\\highcharity\\highcharity",
	"scenarios\\solo\\deltacontrolroom\\deltacontrolroom",
	"scenarios\\solo\\generators\\generators",
	"scenarios\\solo\\forerunnership\\forerunnership",
	"scenarios\\solo\\earthark\\earthark"
};

static char const *multiplayer_map_paths[] =
{
	"scenarios\\multi\\lockout\\lockout",
	"scenarios\\multi\\burialmounds\\burialmounds",
	"scenarios\\multi\\ascension\\ascension",
	"scenarios\\multi\\overboard\\overboard",
	"scenarios\\multi\\cloudcity\\cloudcity",
	"scenarios\\multi\\waterworks\\waterworks",
	"scenarios\\multi\\midship\\midship",
	"scenarios\\multi\\cyclotron\\cyclotron"
};

/* ---------- code */

char const *campaign_level_number_to_path(long level_number)
{
	match_assert(THIS_FILE, 56, NUMBEROF(campaign_map_paths) == NUMBER_OF_CAMPAIGN_LEVELS);

	return level_number_to_path(level_number, NUMBER_OF_CAMPAIGN_LEVELS, campaign_map_paths);
}

long campaign_level_name_to_level_number(char const *map_name)
{
	return level_name_to_level_number(map_name, NUMBER_OF_CAMPAIGN_LEVELS, campaign_map_paths);
}

long campaign_levels_get_next_level(char const *map_name, bool *game_completed)
{
	long level_number = campaign_level_name_to_level_number(map_name);
	long next_level_number = NONE;
	bool last_level = false;

	if (level_number != NONE)
	{
		if (level_number + 1 < NUMBER_OF_CAMPAIGN_LEVELS)
		{
			next_level_number = level_number + 1;
		}
		else
		{
			last_level = true;
		}
	}

	match_assert(THIS_FILE, 86, game_completed);
	*game_completed = last_level;

	return next_level_number;
}

char const *multiplayer_level_number_to_path(long level_number)
{
	match_assert(THIS_FILE, 95, NUMBEROF(multiplayer_map_paths) == NUMBER_OF_MULTIPLAYER_LEVELS);

	return level_number_to_path(level_number, NUMBER_OF_MULTIPLAYER_LEVELS, multiplayer_map_paths);
}

long multiplayer_level_name_to_level_number(char const *map_name)
{
	return level_name_to_level_number(map_name, NUMBER_OF_MULTIPLAYER_LEVELS, multiplayer_map_paths);
}

/* ---------- private code */

static char const *level_number_to_path(long level_number, long level_count, char const **map_paths)
{
	char const *map_path = NULL;

	if (level_number >= 0 && level_number < level_count)
	{
		map_path = map_paths[level_number];
	}

	return map_path;
}

static long level_name_to_level_number(char const *map_name, long level_count, char const **map_paths)
{
	long level_number = NONE;

	for (long level_index = 0; level_index < level_count; level_index++)
	{
		char const *level_name = level_path_to_level_name(map_paths[level_index]);

		if (csstristr(map_name, level_name))
		{
			level_number = level_index;
			break;
		}
	}

	return level_number;
}

static char const *level_path_to_level_name(char const *map_path)
{
	char const *name = map_path;
	char const *separator = strchr(map_path, '\\');

	if (separator)
	{
		name = separator + 1;
	}

	return name;
}
