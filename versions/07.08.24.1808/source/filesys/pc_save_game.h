#ifndef __PC_SAVE_GAME_H__
#define __PC_SAVE_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/system_headers.h"

/* ---------- constants */

enum
{
	k_maximum_save_game_name_length = 128
};

/* ---------- types */

/* the structure of the Xbox, but the directory is a wide path of the PC */
struct XGAME_FIND_DATA
{
	WIN32_FIND_DATAW wfd;
	wchar_t szSaveGameDirectory[MAX_PATH];
	wchar_t szSaveGameName[k_maximum_save_game_name_length];
};

/* ---------- prototypes */

/* The functions of the Xbox for saved games; the names are those of the Xbox (errors of saved_game_files.cpp quote them). */
unsigned long XCreateSaveGame(char const *root_path_name, wchar_t const *save_game_name, unsigned long creation_disposition, unsigned long create_flags, wchar_t *path_buffer, unsigned int path_buffer_size);
unsigned long XDeleteSaveGame(char const *root_path_name, wchar_t const *save_game_name);
HANDLE XFindFirstSaveGame(char const *root_path_name, XGAME_FIND_DATA *find_game_data);
BOOL XFindNextSaveGame(HANDLE find_game, XGAME_FIND_DATA *find_game_data);
BOOL XFindClose(HANDLE find_game);

#endif // __PC_SAVE_GAME_H__
