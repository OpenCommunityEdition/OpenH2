#ifndef __BANNED_PLAYERS_FILE_H__
#define __BANNED_PLAYERS_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_banned_player_file_data;

/* ---------- types */

class c_banned_players_file
{
public:
	static long const k_banned_player_file_version;
	static long const k_banned_player_file_data_size;

	c_banned_players_file();

	/* The caller retains the file buffer and verifies it before lookup. */
	void initialize(void const *banned_player_file_ptr, long data_size);
	bool verify() const;
	dword get_ban_flags(unsigned __int64 id) const;

private:
	s_banned_player_file_data const *m_banned_player_file_data_ptr;
};

#endif // __BANNED_PLAYERS_FILE_H__
