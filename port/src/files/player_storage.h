#ifndef __PLAYER_STORAGE_H__
#define __PLAYER_STORAGE_H__
#pragma once

#include <stdio.h>

bool player_storage_mount(char const *directory);
void player_storage_unmount(void);
bool player_profile_exists(char const *path);
FILE *player_profile_open(char const *path);

#endif
