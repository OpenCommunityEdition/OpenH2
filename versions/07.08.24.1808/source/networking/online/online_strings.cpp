/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "networking/online/online_strings.h"
#include "networking/panorama/xlive_interface.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include <wchar.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\online\\online_strings.cpp"

enum
{
	k_online_string_max_length = 64,
	k_online_string_cache_size = 256,
	k_maximum_pending_online_strings = 32
};

enum
{
	_online_strings_state_idle = 0,
	_online_strings_state_verifying,
	_online_strings_state_finished
};

/* ---------- types */

/* the strings that LIVE has judged: a list with the last used one in front, and an index in alphabetical order */
class c_online_string_cache
{
public:
	void clear();
	void add(wchar_t const *string, bool acceptable);
	bool find(wchar_t const *string, bool *acceptable);

private:
	struct s_cached_string
	{
		wchar_t string[k_online_string_max_length];
		bool acceptable;
		long next;
		long prev;
		long sorted_index;
	};

	long find_sorted_index(wchar_t const *string) const;
	void move_to_head(long actual_index);

	s_cached_string m_strings[k_online_string_cache_size];
	long m_sorted_strings[k_online_string_cache_size];
	long m_length;
	long m_head;
	long m_tail;
};

#pragma pack(push, 1)

struct s_xlive_string_data
{
	word string_size;
	wchar_t *string;
};

struct s_xlive_string_verify_response
{
	word string_count;
	long *string_results;
};

#pragma pack(pop)

/* ---------- prototypes */

extern "C"
{
	unsigned long __stdcall XStringVerify(unsigned long flags, char const *locale, unsigned long string_count, s_xlive_string_data const *strings, unsigned long response_size, s_xlive_string_verify_response *response, s_xlive_overlapped *overlapped);
}

/* ---------- globals */

static bool g_online_string_results[k_maximum_pending_online_strings];
static long g_online_string_request_counts[k_maximum_pending_online_strings];
static byte g_online_string_response_buffer[sizeof(s_xlive_string_verify_response) + k_maximum_pending_online_strings * sizeof(long)];
static c_online_string_cache g_online_string_cache;
static long g_pending_online_string_count;
static wchar_t g_pending_online_strings[k_maximum_pending_online_strings][k_online_string_max_length];
static s_xlive_string_data g_online_string_data[k_maximum_pending_online_strings];
static long g_online_string_unknown;
static s_xlive_overlapped g_online_string_overlapped;
static long g_online_strings_state;
static s_xlive_string_verify_response *g_online_string_response = (s_xlive_string_verify_response *)g_online_string_response_buffer;

/* ---------- private code */

long c_online_string_cache::find_sorted_index(wchar_t const *string) const
{
	long low = 0;
	long high = m_length;

	while (high > low)
	{
		long middle = (low + high) / 2;
		long result = _wcsicmp(string, m_strings[m_sorted_strings[middle]].string);

		if (result == 0)
		{
			return middle;
		}
		else if (result > 0)
		{
			low = middle + 1;
		}
		else
		{
			high = middle;
		}
	}

	return NONE - MIN(NUMBEROF(m_sorted_strings) - 1, high);
}

void c_online_string_cache::move_to_head(long actual_index)
{
	match_assert(THIS_FILE, 122, actual_index>=0);
	match_assert(THIS_FILE, 123, actual_index<m_length);

	match_assert(THIS_FILE, 125, m_head>=0);
	match_assert(THIS_FILE, 126, m_head<m_length);

	match_assert(THIS_FILE, 128, m_tail>=0);
	match_assert(THIS_FILE, 129, m_tail<m_length);

	match_assert(THIS_FILE, 131, m_head==-1 || m_strings[m_head].prev==-1);
	match_assert(THIS_FILE, 132, m_tail==-1 || m_strings[m_tail].next==-1);

	if (m_head != actual_index)
	{
		if (m_tail == actual_index)
		{
			m_tail = m_strings[actual_index].prev;
			m_strings[m_tail].next = NONE;
		}
		else
		{
			m_strings[m_strings[actual_index].prev].next = m_strings[actual_index].next;
			m_strings[m_strings[actual_index].next].prev = m_strings[actual_index].prev;
		}

		m_strings[actual_index].prev = NONE;
		m_strings[actual_index].next = m_head;
		m_strings[m_head].prev = actual_index;
		m_head = actual_index;
	}
}

void c_online_string_cache::add(wchar_t const *string, bool acceptable)
{
	match_assert(THIS_FILE, 169, m_head==-1 || m_strings[m_head].prev==-1);
	match_assert(THIS_FILE, 170, m_tail==-1 || m_strings[m_tail].next==-1);

	long sorted_index = find_sorted_index(string);
	if (sorted_index < 0)
	{
		long actual_index;

		sorted_index = NONE - sorted_index;

		if (m_length < NUMBEROF(m_strings))
		{
			actual_index = m_length;

			wcsncpy_s(m_strings[actual_index].string, string, _TRUNCATE);
			m_strings[actual_index].acceptable = acceptable;
			m_strings[actual_index].next = m_head;
			m_strings[actual_index].prev = NONE;

			if (m_head == NONE)
			{
				match_assert(THIS_FILE, 192, m_tail==-1);
				m_tail = actual_index;
			}
			else
			{
				m_strings[m_head].prev = actual_index;
			}
			m_head = actual_index;

			for (long index = m_length; index > sorted_index; index--)
			{
				m_sorted_strings[index] = m_sorted_strings[index - 1];
				m_strings[m_sorted_strings[index]].sorted_index = index;
			}
			m_sorted_strings[sorted_index] = actual_index;
			m_strings[actual_index].sorted_index = sorted_index;
			m_length++;
		}
		else
		{
			match_assert(THIS_FILE, 214, m_head>=0);
			match_assert(THIS_FILE, 215, m_head<m_length);

			match_assert(THIS_FILE, 217, m_tail>=0);
			match_assert(THIS_FILE, 218, m_tail<m_length);

			/* the string that nobody has asked for the longest time makes room */
			actual_index = m_tail;

			wcsncpy_s(m_strings[actual_index].string, string, _TRUNCATE);
			m_strings[actual_index].acceptable = acceptable;
			move_to_head(actual_index);

			if (sorted_index < m_strings[actual_index].sorted_index)
			{
				for (long index = m_strings[actual_index].sorted_index; index > sorted_index; index--)
				{
					m_sorted_strings[index] = m_sorted_strings[index - 1];
					m_strings[m_sorted_strings[index]].sorted_index = index;
				}
				m_sorted_strings[sorted_index] = actual_index;
				m_strings[actual_index].sorted_index = sorted_index;
			}
			else if (sorted_index > m_strings[actual_index].sorted_index)
			{
				for (long index = m_strings[actual_index].sorted_index; index < sorted_index; index++)
				{
					m_sorted_strings[index] = m_sorted_strings[index + 1];
					m_strings[m_sorted_strings[index]].sorted_index = index;
				}
				m_sorted_strings[sorted_index] = actual_index;
				m_strings[actual_index].sorted_index = sorted_index;
			}
		}
	}
	else
	{
		m_strings[m_sorted_strings[sorted_index]].acceptable = acceptable;
		move_to_head(m_sorted_strings[sorted_index]);
	}
}

void c_online_string_cache::clear()
{
	csmemset(m_strings, 0, sizeof(m_strings));
	csmemset(m_sorted_strings, 0, sizeof(m_sorted_strings));
	m_length = 0;
	m_head = NONE;
	m_tail = NONE;
}

bool c_online_string_cache::find(wchar_t const *string, bool *acceptable)
{
	match_assert(THIS_FILE, 269, m_head==-1 || m_strings[m_head].prev==-1);
	match_assert(THIS_FILE, 270, m_tail==-1 || m_strings[m_tail].next==-1);

	long sorted_index = find_sorted_index(string);
	bool found = false;
	bool string_acceptable = false;
	if (sorted_index >= 0)
	{
		move_to_head(m_sorted_strings[sorted_index]);
		string_acceptable = m_strings[m_sorted_strings[sorted_index]].acceptable;
		found = true;
	}

	if (acceptable != NULL)
	{
		*acceptable = string_acceptable;
	}

	return found;
}

/* ---------- public code */

void online_strings_initialize()
{
	g_online_string_cache.clear();
}

void online_strings_dispose()
{
	if (g_online_strings_state == _online_strings_state_verifying)
	{
		online_strings_update();
		if (g_online_strings_state == _online_strings_state_verifying)
		{
			XCancelOverlapped(&g_online_string_overlapped);
		}
		online_strings_update();
		while (g_online_strings_state == _online_strings_state_verifying)
		{
			Sleep(10);
			online_strings_update();
		}
	}
}

void online_strings_update()
{
	long initial_state;

	do
	{
		initial_state = g_online_strings_state;

		switch (g_online_strings_state)
		{
		case _online_strings_state_idle:
			if (g_pending_online_string_count > 0)
			{
				csmemset(&g_online_string_overlapped, 0, sizeof(g_online_string_overlapped));
				csmemset(g_online_string_response_buffer, 0, sizeof(g_online_string_response_buffer));
				csmemset(g_online_string_results, 0, sizeof(g_online_string_results));
				g_online_string_response->string_count = (word)g_pending_online_string_count;
				g_online_string_unknown = 0;

				unsigned long error = XStringVerify(
					0,
					"en-us",
					g_pending_online_string_count,
					g_online_string_data,
					sizeof(s_xlive_string_verify_response) + g_pending_online_string_count * sizeof(long),
					g_online_string_response,
					&g_online_string_overlapped);

				if (error == ERROR_SUCCESS)
				{
					for (long string_index = 0; string_index < g_pending_online_string_count; string_index++)
					{
						if (string_index < (unsigned long)g_online_string_response->string_count)
						{
							g_online_string_results[string_index] = g_online_string_response->string_results[string_index] == 0;
						}
						else
						{
							g_online_string_results[string_index] = false;
						}
					}
					g_online_strings_state = _online_strings_state_finished;
				}
				else
				{
					g_online_strings_state = error == ERROR_IO_PENDING ? _online_strings_state_verifying : _online_strings_state_finished;
				}
			}
			break;

		case _online_strings_state_verifying:
			{
				unsigned long error = XGetOverlappedResult(&g_online_string_overlapped, NULL, FALSE);

				if (error == ERROR_SUCCESS)
				{
					for (long string_index = 0; string_index < g_pending_online_string_count; string_index++)
					{
						if (string_index < (unsigned long)g_online_string_response->string_count)
						{
							g_online_string_results[string_index] = g_online_string_response->string_results[string_index] == 0;
						}
						else
						{
							g_online_string_results[string_index] = false;
						}
					}
					g_online_strings_state = _online_strings_state_finished;
				}
				else if (error != ERROR_IO_INCOMPLETE)
				{
					g_online_strings_state = _online_strings_state_finished;
				}
			}
			break;

		case _online_strings_state_finished:
			{
				for (long string_index = 0; string_index < g_pending_online_string_count; string_index++)
				{
					g_online_string_cache.add(g_pending_online_strings[string_index], g_online_string_results[string_index]);
				}

				g_pending_online_string_count = 0;
				csmemset(g_online_string_request_counts, 0, sizeof(g_online_string_request_counts));
				csmemset(g_pending_online_strings, 0, sizeof(g_pending_online_strings));
				g_online_strings_state = _online_strings_state_idle;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 432);
			break;
		}
	}
	while (g_online_strings_state != initial_state);
}

bool online_string_verify(wchar_t const *string, bool *acceptable)
{
	bool verified = false;

	if (string[0] == 0)
	{
		*acceptable = true;
		verified = true;
	}
	else if (g_online_string_cache.find(string, acceptable))
	{
		verified = true;
	}
	else if (g_online_strings_state == _online_strings_state_idle && g_pending_online_string_count < NUMBEROF(g_pending_online_strings))
	{
		bool pending = false;

		match_assert(THIS_FILE, 456, wcslen(string)<k_online_string_max_length);

		for (long string_index = 0; string_index < g_pending_online_string_count; string_index++)
		{
			if (_wcsicmp(g_pending_online_strings[string_index], string) == 0)
			{
				g_online_string_request_counts[string_index]++;
				pending = true;
				break;
			}
		}

		if (!pending)
		{
			wcsncpy_s(g_pending_online_strings[g_pending_online_string_count], string, _TRUNCATE);
			g_online_string_data[g_pending_online_string_count].string = g_pending_online_strings[g_pending_online_string_count];
			g_online_string_data[g_pending_online_string_count].string_size = (word)((wcslen(g_pending_online_strings[g_pending_online_string_count]) + 1) * sizeof(wchar_t));
			g_online_string_request_counts[g_pending_online_string_count] = 1;
			g_pending_online_string_count++;
		}
	}

	return verified;
}

static void online_strings_get_multiplayer_text(string_id string, c_static_wchar_string<512> *buffer)
{
	s_game_globals *game_globals = (scenario_try_and_get_game_globals)();

	if (game_globals != NULL && game_globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		match_assert(THIS_FILE, 497, multiplayer_globals);

		s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->universal, 0, s_multiplayer_universal_globals_definition);
		match_assert(THIS_FILE, 499, universal_data);

		if (universal_data->multiplayer_text.index != NONE)
		{
			string_list_get_normal_string(universal_data->multiplayer_text.index, string, buffer);
		}
	}
}

void online_strings_censor_map_name(wchar_t *map_name, long map_name_size)
{
	match_assert(THIS_FILE, 513, map_name);

	c_static_wchar_string<512> censored_name;
	online_strings_get_multiplayer_text(_string_id_mp_censored_custom_map, &censored_name);
	wcsncpy_s(map_name, map_name_size, censored_name.get_string(), _TRUNCATE);
}

void online_strings_censor_variant_name(wchar_t *variant_name, long variant_name_size)
{
	match_assert(THIS_FILE, 524, variant_name);

	c_static_wchar_string<512> censored_name;
	online_strings_get_multiplayer_text(_string_id_mp_censored_custom_variant, &censored_name);
	wcsncpy_s(variant_name, variant_name_size, censored_name.get_string(), _TRUNCATE);
}

void online_strings_censor_squad_status(
	word acceptable_strings,
	wchar_t *session_description,
	long session_description_size,
	wchar_t *first_map_name,
	long first_map_name_size,
	wchar_t *first_variant_name,
	long first_variant_name_size,
	wchar_t *second_map_name,
	long second_map_name_size,
	wchar_t *second_variant_name,
	long second_variant_name_size)
{
	if (session_description != NULL && !TEST_BIT(acceptable_strings, 0))
	{
		session_description[0] = 0;
	}
	if (first_map_name != NULL && !TEST_BIT(acceptable_strings, 1))
	{
		online_strings_censor_map_name(first_map_name, first_map_name_size);
	}
	if (second_map_name != NULL && !TEST_BIT(acceptable_strings, 3))
	{
		online_strings_censor_map_name(second_map_name, second_map_name_size);
	}
	if (first_variant_name != NULL && !TEST_BIT(acceptable_strings, 2))
	{
		online_strings_censor_variant_name(first_variant_name, first_variant_name_size);
	}
	if (second_variant_name != NULL && !TEST_BIT(acceptable_strings, 4))
	{
		online_strings_censor_variant_name(second_variant_name, second_variant_name_size);
	}
}
