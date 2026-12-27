/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "input/input_abstraction.h"
#include "math/random_math.h"
#include "networking/network_globals.h"
#include "networking/online/online_cheater.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_data_section.h"
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\online_cheater.cpp"

enum
{
	k_cheater_maximum_bytes_of_emptiness = 64
};

/* what the page is filled with, so that it does not look special */
enum
{
	_cheater_filler_random_long = 0,
	_cheater_filler_random_boolean,
	_cheater_filler_random_pointer,
	_cheater_filler_emptiness,
	k_cheater_filler_count
};

enum
{
	_cheater_pointer_network_globals = 0,
	_cheater_pointer_mouse_input_strings,
	_cheater_pointer_friends,
	_cheater_pointer_campaign_team_names,
	k_cheater_pointer_count
};

enum
{
	k_cheater_field_count = 2
};

/* ---------- types */

struct s_cheater_field
{
	long offset;
	long size;
};

struct s_cheater_globals
{
	unsigned long detection_memory_size;
	void *detection_memory_page;
};

/* ---------- prototypes */

void cheater_fill_memory(byte *memory, unsigned long bytes_remaining);
s_cheater_field const *cheater_field_get(long cheat_type);

/* ---------- globals */

static s_cheater_field const g_cheater_fields[k_cheater_field_count] =
{
	{ 1272, 32 },
	{ 423, 12 }
};

/* it does not say what it is for */
static wchar_t const *g_cheater_data_section_name = L"Achievement Progress";

bool g_cheater_test_enabled = false;
static bool g_cheater_detected = false;
s_cheater_globals g_cheater_globals = { 0, NULL };

/* ---------- public code */

void cheater_fill_memory(byte *memory, unsigned long memory_size)
{
	unsigned long bytes_remaining = memory_size;
	byte *current_byte = memory;

	while (bytes_remaining > 0)
	{
		bool out_of_space = false;
		unsigned long bytes_written = 0;

		switch (_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 95, 0, k_cheater_filler_count))
		{
		case _cheater_filler_random_long:
			if (bytes_remaining >= sizeof(unsigned long))
			{
				*(unsigned long *)current_byte = _random(get_local_random_seed_address(), NULL, THIS_FILE, 103);
				bytes_written = sizeof(unsigned long);
			}
			else
			{
				out_of_space = true;
			}
			break;

		case _cheater_filler_random_boolean:
			if (bytes_remaining >= sizeof(bool))
			{
				*(bool *)current_byte = _random_boolean(get_local_random_seed_address(), NULL, THIS_FILE, 115);
				bytes_written = sizeof(bool);
			}
			else
			{
				out_of_space = true;
			}
			break;

		case _cheater_filler_random_pointer:
			if (bytes_remaining >= sizeof(void *))
			{
				long pointer_type = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 127, 0, k_cheater_pointer_count);
				byte *pointer = NULL;
				unsigned short pointer_offset = _random(get_local_random_seed_address(), NULL, THIS_FILE, 129);

				switch (pointer_type)
				{
				case _cheater_pointer_network_globals:
					pointer = (byte *)&network_globals;
					break;
				case _cheater_pointer_mouse_input_strings:
					pointer = (byte *)mouse_input_strings;
					break;
				case _cheater_pointer_friends:
					pointer = (byte *)panorama_friends_get();
					break;
				case _cheater_pointer_campaign_team_names:
					pointer = (byte *)global_campaign_team_names;
					break;
				default:
					match_unreachable(THIS_FILE, 146);
					break;
				}

				*(byte **)current_byte = pointer + pointer_offset;
				bytes_written = sizeof(void *);
			}
			else
			{
				out_of_space = true;
			}
			break;

		case _cheater_filler_emptiness:
			if (bytes_remaining >= sizeof(unsigned long))
			{
				unsigned long bytes_of_emptiness = _random_range(
					get_local_random_seed_address(),
					NULL,
					THIS_FILE,
					160,
					sizeof(unsigned long),
					MIN(k_cheater_maximum_bytes_of_emptiness, bytes_remaining)) & ~(sizeof(unsigned long) - 1);

				match_assert(THIS_FILE, 162, bytes_of_emptiness<=bytes_remaining);
				csmemset(current_byte, 0, bytes_of_emptiness);
				bytes_written = bytes_of_emptiness;
			}
			else
			{
				out_of_space = true;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 174);
			break;
		}

		current_byte += bytes_written;
		bytes_remaining -= bytes_written;

		if (out_of_space)
		{
			if (bytes_remaining > 0)
			{
				csmemset(current_byte, 0, bytes_remaining);
			}
			break;
		}
	}
}

s_cheater_field const *cheater_field_get(long cheat_type)
{
	return &g_cheater_fields[cheat_type];
}

bool online_cheater_initialize()
{
	MEMORY_BASIC_INFORMATION memory_info = { 0 };

	g_cheater_globals.detection_memory_page = VirtualAlloc(NULL, 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (g_cheater_globals.detection_memory_page == NULL)
	{
		return false;
	}

	if (VirtualQuery(g_cheater_globals.detection_memory_page, &memory_info, sizeof(memory_info)) != 0)
	{
		match_assert(THIS_FILE, 239, memory_info.BaseAddress==g_cheater_globals.detection_memory_page);
		match_assert(THIS_FILE, 240, memory_info.State & MEM_COMMIT);
		match_assert(THIS_FILE, 241, memory_info.Protect==PAGE_READWRITE);
		match_assert(THIS_FILE, 242, memory_info.RegionSize>0);
		g_cheater_globals.detection_memory_size = memory_info.RegionSize;
	}

	if (g_cheater_globals.detection_memory_size == 0)
	{
		return false;
	}

	cheater_fill_memory((byte *)g_cheater_globals.detection_memory_page, g_cheater_globals.detection_memory_size);

	for (long field_index = 0; field_index < k_cheater_field_count; field_index++)
	{
		s_cheater_field const *field = cheater_field_get(field_index);

		csmemset((byte *)g_cheater_globals.detection_memory_page + field->offset, 0, field->size);
	}

	return panorama_register_data_section(
		g_cheater_globals.detection_memory_page,
		g_cheater_globals.detection_memory_size,
		g_cheater_data_section_name);
}

void online_cheater_dispose()
{
	if (g_cheater_globals.detection_memory_page != NULL && g_cheater_globals.detection_memory_size > 0)
	{
		panorama_unregister_data_section(g_cheater_data_section_name);
		VirtualFree(g_cheater_globals.detection_memory_page, 0, MEM_RELEASE);
		g_cheater_globals.detection_memory_page = NULL;
		g_cheater_globals.detection_memory_size = 0;
	}
}

void online_cheater_caught(long cheat_type, unsigned long cheat_data)
{
	if (g_cheater_globals.detection_memory_page != NULL && g_cheater_globals.detection_memory_size > 0)
	{
		if (panorama_unregister_data_section(g_cheater_data_section_name))
		{
			*(unsigned long *)((byte *)g_cheater_globals.detection_memory_page + cheater_field_get(cheat_type)->offset) = cheat_data;

			if (!panorama_register_data_section(
				g_cheater_globals.detection_memory_page,
				g_cheater_globals.detection_memory_size,
				g_cheater_data_section_name))
			{
				match_vassert(THIS_FILE, 337, FALSE, "online cheater: failed to re-register when cheater caught");
			}
		}
		else
		{
			match_vassert(THIS_FILE, 343, FALSE, "online cheater: failed to unregister when cheater caught");
		}
	}
	else
	{
		match_vassert(THIS_FILE, 350, FALSE, "online cheat: no valloc'ed memory when cheater caught");
	}
}

bool online_cheater_detected()
{
	return g_cheater_detected;
}

void online_cheater_update()
{
}

void test_cheating_detect()
{
	online_cheater_caught(0, 31337);
}

void online_cheater_test_enable()
{
	g_cheater_test_enabled = true;
}

void online_cheater_test_disable()
{
	g_cheater_test_enabled = false;
}
