/*
BANNED_PLAYERS_FILE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "interface/banned_players_file.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\banned_players_file.cpp"

enum
{
	k_maximum_banned_players = 0x8000
};

/* ---------- types */

#pragma pack(push, 4)

struct s_banned_player_file_entry
{
	unsigned __int64 id;
	dword flags;
};

struct s_banned_player_file_data
{
	long version;
	long player_count;
	s_banned_player_file_entry players[k_maximum_banned_players];
};

#pragma pack(pop)

typedef char t_banned_player_file_entry_layout[
	sizeof(s_banned_player_file_entry) == 12 && offsetof(s_banned_player_file_entry, flags) == 8 ? 1 : -1];
typedef char t_banned_player_file_data_layout[
	sizeof(s_banned_player_file_data) == 0x60008 &&
	offsetof(s_banned_player_file_data, player_count) == 4 &&
	offsetof(s_banned_player_file_data, players) == 8 ? 1 : -1];

/* ---------- prototypes */

static long banned_player_bsearch_proc(void const *inA, void const *inB, void const *);

/* ---------- globals */

long const c_banned_players_file::k_banned_player_file_version = 1;
long const c_banned_players_file::k_banned_player_file_data_size = sizeof(s_banned_player_file_data);

/* ---------- code */

c_banned_players_file::c_banned_players_file() :
	m_banned_player_file_data_ptr(NULL)
{
}

void c_banned_players_file::initialize(void const *banned_player_file_ptr, long data_size)
{
	match_assert(THIS_FILE, 73, banned_player_file_ptr);
	match_assert(THIS_FILE, 74, data_size==k_banned_player_file_data_size);

	m_banned_player_file_data_ptr = (s_banned_player_file_data const *)banned_player_file_ptr;
}

bool c_banned_players_file::verify() const
{
	bool valid_version = true;
	bool valid_player_count = true;
	bool players_in_order = true;

	match_assert(THIS_FILE, 88, m_banned_player_file_data_ptr);

	if (m_banned_player_file_data_ptr->version != k_banned_player_file_version)
	{
		valid_version = false;
		error(_error_silent, "ui:banned_players_file: invalid banned player file (bad version number)");
	}
	else if (m_banned_player_file_data_ptr->player_count < 0 ||
		m_banned_player_file_data_ptr->player_count > k_maximum_banned_players)
	{
		valid_player_count = false;
		error(_error_silent, "ui:banned_players_file: invalid banned player file (bad player count)");
	}
	else
	{
		for (long player_index = 1; player_index < m_banned_player_file_data_ptr->player_count; player_index++)
		{
			if (m_banned_player_file_data_ptr->players[player_index - 1].id >=
				m_banned_player_file_data_ptr->players[player_index].id)
			{
				players_in_order = false;
				error(_error_silent, "ui:banned_players_file: invalid banned player file (out of order)");
			}
		}
	}

	return valid_version && valid_player_count && players_in_order;
}

static long banned_player_bsearch_proc(void const *inA, void const *inB, void const *)
{
	match_assert(THIS_FILE, 178, inA);
	match_assert(THIS_FILE, 179, inB);

	unsigned __int64 a = ((s_banned_player_file_entry const *)inA)->id;
	unsigned __int64 b = ((s_banned_player_file_entry const *)inB)->id;
	long result = 0;
	if (a > b)
	{
		result = 1;
	}
	else if (a < b)
	{
		result = -1;
	}

	return result;
}

dword c_banned_players_file::get_ban_flags(unsigned __int64 id) const
{
	dword flags = 0;
	match_assert(THIS_FILE, 127, m_banned_player_file_data_ptr);
	match_assert(THIS_FILE, 128, id!=0);

	if (m_banned_player_file_data_ptr->player_count > 0 &&
		m_banned_player_file_data_ptr->player_count < k_maximum_banned_players)
	{
		s_banned_player_file_entry key;
		key.flags = 0;
		key.id = id;
		long player_index = bsearch_elements(&key, m_banned_player_file_data_ptr->players,
			m_banned_player_file_data_ptr->player_count, sizeof(key), banned_player_bsearch_proc, NULL);

		dword id_words[2];
		if (player_index != NONE)
		{
			flags = m_banned_player_file_data_ptr->players[player_index].flags;
			csmemcpy(id_words, &id, sizeof(id_words));
			error(_error_silent, "BANHAMMER: DISCOVERED BANNED ID : %x, %x, %x", id_words[0], id_words[1], flags);
		}
		else
		{
			csmemcpy(id_words, &id, sizeof(id_words));
			error(_error_silent, "BANHAMMER: VALIDATED UNBANNED ID : %x, %x", id_words[0], id_words[1]);
		}
	}

	return flags;
}
