#ifndef __XBOX_SAVED_GAME_IO_H__
#define __XBOX_SAVED_GAME_IO_H__
#pragma once

#include "cseries/cseries.h"
#include "xbox/files.h"

struct s_mini_saved_game_io_completion;

#ifndef OPENH2_VERIFY_SEP27
struct s_enumerated_saved_game_file;
xbox::HANDLE saved_game_open_auxilary_write(char const *path, unsigned long header_size, unsigned long data_size, bool reserve);
bool player_profile_finish_rename(void);
bool saved_game_delete_profile(s_enumerated_saved_game_file const &file, wchar_t const *name);
wchar_t const *saved_game_get_profile_prefix(e_language language);
bool is_player_variant_path(char const *path);
void saved_game_read_variant(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
#endif

bool is_player_profile_path(char const *path);
void saved_game_read_profile(char const *path, void *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);
void saved_game_write_profile(char const *path, void const *data, long size, bool non_roamable,
	s_mini_saved_game_io_completion *completion);

#endif
