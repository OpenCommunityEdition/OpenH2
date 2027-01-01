#ifndef __XBOX_SAVED_GAME_IO_H__
#define __XBOX_SAVED_GAME_IO_H__
#pragma once

#include "cseries/cseries.h"
#include "saved_games/saved_game_files.h"
#include "xbox/files.h"

#ifndef OPENH2_VERIFY_SEP27
xbox::HANDLE saved_game_open_auxilary_write(char const *path, unsigned long header_size, unsigned long data_size, bool reserve);
bool player_save_finish_rename(void);
bool saved_game_file_can_delete(long index);
bool saved_game_delete_file(s_enumerated_saved_game_file const &file, wchar_t const *name);
void saved_game_get_display_prefix(e_saved_game_file_type type, e_language language, c_static_wchar_string<256> *prefix);
bool is_player_variant_path(char const *path);
bool is_player_playlist_path(char const *path);
void saved_game_read_playlist(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
bool write_game_variant_metadata_image(char const *path, e_saved_game_file_type type, byte const (&image)[4096]);
void saved_game_read_variant(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
void saved_game_write_variant(char const *path, void const *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
#endif

bool is_player_profile_path(char const *path);
void saved_game_read_profile(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
void saved_game_write_profile(char const *path, void const *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);

#endif
