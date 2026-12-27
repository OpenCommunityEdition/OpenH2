#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\online_strings.cpp"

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

/* ---------- public code */

void online_strings_get_multiplayer_text(string_id string, c_static_wchar_string<512> *buffer)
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
