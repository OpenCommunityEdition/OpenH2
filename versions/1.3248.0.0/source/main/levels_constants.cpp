/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels_constants.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\levels_constants.cpp"

#ifndef NULL
#define NULL 0
#endif

#define LEVEL_CONSTANT(map_id, mcc_map_id, path) { map_id, mcc_map_id, path, L##path }

/* ---------- external declarations */

extern "C" wchar_t const *wcsstr(wchar_t const *string, wchar_t const *substring);

/* ---------- globals */

extern s_level_constant const k_level_constants[k_level_constant_count] =
{
	LEVEL_CONSTANT(1, 29, "scenarios\\solo\\00a_introduction\\00a_introduction"),
	LEVEL_CONSTANT(101, 30, "scenarios\\solo\\01a_tutorial\\01a_tutorial"),
	LEVEL_CONSTANT(105, 31, "scenarios\\solo\\01b_spacestation\\01b_spacestation"),
	LEVEL_CONSTANT(301, 32, "scenarios\\solo\\03a_oldmombasa\\03a_oldmombasa"),
	LEVEL_CONSTANT(305, 33, "scenarios\\solo\\03b_newmombasa\\03b_newmombasa"),
	LEVEL_CONSTANT(401, 34, "scenarios\\solo\\04a_gasgiant\\04a_gasgiant"),
	LEVEL_CONSTANT(405, 35, "scenarios\\solo\\04b_floodlab\\04b_floodlab"),
	LEVEL_CONSTANT(501, 36, "scenarios\\solo\\05a_deltaapproach\\05a_deltaapproach"),
	LEVEL_CONSTANT(505, 37, "scenarios\\solo\\05b_deltatowers\\05b_deltatowers"),
	LEVEL_CONSTANT(601, 38, "scenarios\\solo\\06a_sentinelwalls\\06a_sentinelwalls"),
	LEVEL_CONSTANT(605, 39, "scenarios\\solo\\06b_floodzone\\06b_floodzone"),
	LEVEL_CONSTANT(701, 40, "scenarios\\solo\\07a_highcharity\\07a_highcharity"),
	LEVEL_CONSTANT(801, 42, "scenarios\\solo\\07b_forerunnership\\07b_forerunnership"),
	LEVEL_CONSTANT(705, 41, "scenarios\\solo\\08a_deltacliffs\\08a_deltacliffs"),
	LEVEL_CONSTANT(805, 43, "scenarios\\solo\\08b_deltacontrol\\08b_deltacontrol"),
	LEVEL_CONSTANT(80, 45, "scenarios\\multi\\ascension\\ascension"),
	LEVEL_CONSTANT(1201, 60, "scenarios\\multi\\backwash\\backwash"),
	LEVEL_CONSTANT(100, 48, "scenarios\\multi\\halo\\beavercreek\\beavercreek"),
	LEVEL_CONSTANT(60, 49, "scenarios\\multi\\burial_mounds\\burial_mounds"),
	LEVEL_CONSTANT(110, 52, "scenarios\\multi\\halo\\coagulation\\coagulation"),
	LEVEL_CONSTANT(70, 50, "scenarios\\multi\\colossus\\colossus"),
	LEVEL_CONSTANT(1300, 56, "scenarios\\multi\\containment\\containment"),
	LEVEL_CONSTANT(10, 47, "scenarios\\multi\\cyclotron\\cyclotron"),
	LEVEL_CONSTANT(1302, 58, "scenarios\\multi\\deltatap\\deltatap"),
	LEVEL_CONSTANT(1200, 63, "scenarios\\multi\\dune\\dune"),
	LEVEL_CONSTANT(1001, 61, "scenarios\\multi\\elongation\\elongation"),
	LEVEL_CONSTANT(120, 55, "scenarios\\multi\\marathon\\foundation\\foundation"),
	LEVEL_CONSTANT(1002, 62, "scenarios\\multi\\marathon\\gemini\\gemini"),
	LEVEL_CONSTANT(800, 53, "scenarios\\multi\\headlong\\headlong"),
	LEVEL_CONSTANT(50, 44, "scenarios\\multi\\lockout\\lockout"),
	LEVEL_CONSTANT(20, 46, "scenarios\\multi\\midship\\midship"),
	LEVEL_CONSTANT(444678, 68, "scenarios\\multi\\needle\\needle"),
	LEVEL_CONSTANT(91101, 67, "scenarios\\multi\\street_sweeper\\street_sweeper"),
	LEVEL_CONSTANT(1101, 64, "scenarios\\multi\\triplicate\\triplicate"),
	LEVEL_CONSTANT(1000, 59, "scenarios\\multi\\turf\\turf"),
	LEVEL_CONSTANT(1109, 57, "scenarios\\multi\\halo\\warlock\\warlock"),
	LEVEL_CONSTANT(40, 54, "scenarios\\multi\\waterworks\\waterworks"),
	LEVEL_CONSTANT(30, 51, "scenarios\\multi\\zanzibar\\zanzibar"),
	LEVEL_CONSTANT(1239, 66, "scenarios\\multi\\halo\\highplains\\highplains"),
	LEVEL_CONSTANT(1240, 65, "scenarios\\multi\\halo\\derelict\\derelict")
};

/* ---------- code */

long levels_constants_get_mcc_map_id_from_map_id(long map_id)
{
	long result = NONE;

	for (s_level_constant const &entry : k_level_constants)
	{
		if (entry.map_id == map_id)
		{
			result = entry.mcc_map_id;
			break;
		}
	}

	return result;
}

long levels_constants_get_mcc_map_id_from_path(wchar_t const *scenario_path)
{
	match_assert(THIS_FILE, 159, scenario_path);

	for (s_level_constant const &entry : k_level_constants)
	{
		if (wcsstr(scenario_path, tag_name_strip_path(entry.scenario_path_wide)) != 0)
		{
			return entry.mcc_map_id;
		}
	}

	return NONE;
}

long levels_constants_get_map_id_from_mcc_map_id(long mcc_map_id)
{
	long result = NONE;

	for (s_level_constant const &entry : k_level_constants)
	{
		if (mcc_map_id == entry.mcc_map_id)
		{
			result = entry.map_id;
			break;
		}
	}

	return result;
}

char const *levels_constants_get_map_name_from_mcc_map_id(long mcc_map_id)
{
	for (s_level_constant const &entry : k_level_constants)
	{
		if (mcc_map_id == entry.mcc_map_id)
		{
			char const *name = tag_name_strip_path(entry.scenario_path);
			if (name != NULL)
			{
				return name;
			}
			return "";
		}
	}

	return "";
}
