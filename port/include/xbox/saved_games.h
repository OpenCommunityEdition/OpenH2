#ifndef __XBOX_SAVED_GAMES_H__
#define __XBOX_SAVED_GAMES_H__
#pragma once

#include "xbox/files.h"

namespace xbox
{
typedef unsigned long DWORD;
struct ULARGE_INTEGER
{
	unsigned long long QuadPart;
};

/* Only the directory and display name used by enumerate_memory_unit. */
struct XGAME_FIND_DATA
{
	char szSaveGameDirectory[20];
	wchar_t szSaveGameName[128];
};

#ifndef OPENH2_VERIFY_SEP27
enum : unsigned long { E_FAIL = 0x80004005 };
bool read_game_variant_metadata_image(unsigned char (&image)[4096]);
#endif
HANDLE XFindFirstSaveGame(char const *root, XGAME_FIND_DATA *data);
BOOL XFindNextSaveGame(HANDLE handle, XGAME_FIND_DATA *data);
BOOL XFindClose(HANDLE handle);
DWORD XCreateSaveGame(char const *root, wchar_t const *name, DWORD disposition, DWORD flags, char *directory, DWORD size);
DWORD XDeleteSaveGame(char const *root, wchar_t const *name);
DWORD XGetDiskClusterSize(char const *root);
BOOL GetDiskFreeSpaceEx(char const *root, ULARGE_INTEGER *available, ULARGE_INTEGER *total, ULARGE_INTEGER *free_bytes);
}

#endif
