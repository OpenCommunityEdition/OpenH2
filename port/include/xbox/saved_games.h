#ifndef __XBOX_SAVED_GAMES_H__
#define __XBOX_SAVED_GAMES_H__
#pragma once

#include "xbox/files.h"

namespace xbox
{
/* Only the fields consumed by sep27 enumerate_memory_unit. */
struct XGAME_FIND_DATA
{
	char szSaveGameDirectory[20];
	wchar_t szSaveGameName[128];
};

HANDLE XFindFirstSaveGame(char const *root, XGAME_FIND_DATA *data);
BOOL XFindNextSaveGame(HANDLE handle, XGAME_FIND_DATA *data);
BOOL XFindClose(HANDLE handle);
}

#endif
