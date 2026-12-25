#ifndef __PLAYLIST_H__
#define __PLAYLIST_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	k_playlist_name_length = 32,
	k_maximum_playlist_entries = 100,
	k_playlist_entry_map_name_count = 9,
	k_playlist_entry_map_name_length = 32
};

/* ---------- types */

enum e_controller_index;
enum e_map_id;

struct s_playlist_map_name
{
	wchar_t name[k_playlist_entry_map_name_length];
};

struct s_game_variant_playlist_entry
{
	long unknown0;
	e_map_id map_id;
	/* one for every language */
	s_playlist_map_name map_names[k_playlist_entry_map_name_count];
	long preference;
	s_game_variant variant;
};

struct s_game_variant_playlist
{
	long unknown0;
	wchar_t name[k_playlist_name_length];
	long number_of_entries;
	s_game_variant_playlist_entry entry[k_maximum_playlist_entries];
};

/* ---------- prototypes */

void playlists_initialize(void);
void playlists_dispose(void);
void playlists_enumerate_available_to_controller(e_controller_index controller_index, word *count, long *const saved_game_file_indices);
long playlist_new(e_controller_index controller_index, wchar_t *const name);
bool playlist_get(long saved_game_file_index, s_game_variant_playlist *playlist);
bool playlist_get_by_name(wchar_t const *saved_game_file_name, s_game_variant_playlist *playlist, long *out_saved_game_file_index);
bool playlist_save(long saved_game_file_index, s_game_variant_playlist *playlist);

#endif // __PLAYLIST_H__
