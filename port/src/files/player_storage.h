#ifndef __PLAYER_STORAGE_H__
#define __PLAYER_STORAGE_H__
#pragma once

#include "xbox/files.h"
#include <stdio.h>

/* ---------- types */

enum e_player_save_result
{
	_player_save_unavailable,
	_player_save_damaged,
	_player_save_write_failed,
	_player_save_written
};

/* ---------- prototypes */

bool player_storage_mount(char const *directory);
void player_storage_unmount(void);
bool player_profile_exists(char const *path);
bool player_save_create(char const *path);
#ifndef OPENH2_VERIFY_SEP27
bool player_game_file_exists(char const *path);
FILE *player_game_file_open(char const *path);
e_player_save_result player_variant_publish(char const *path, char const *leaf, void const *data, size_t size,
	bool (*verify)(FILE *file, void const *data, wchar_t const *dashboard));
FILE *player_auxilary_open(char const *path, unsigned long *size);
xbox::HANDLE player_auxilary_create(char const *path, unsigned long capacity, bool reserve,
	bool (*verify)(FILE *profile, wchar_t const *name, FILE *previous));
bool player_auxilary_finish(FILE *file, bool commit);
namespace xbox
{
	HANDLE player_profile_copy_handle(FILE *file, unsigned long size, bool writable);
	HANDLE player_auxilary_write_handle(FILE *file, unsigned long capacity);
}

bool player_save_begin_rename(char const *path, wchar_t const *name, unsigned long size,
	xbox::HANDLE *source, xbox::HANDLE *destination, bool (*verify)(FILE *, wchar_t const *, FILE *, char const *));
bool player_save_delete(char const *path, wchar_t const *name, bool (*verify)(FILE *, wchar_t const *, FILE *, char const *));
#endif
e_player_save_result player_profile_publish(char const *path, void const *data, size_t size,
	bool (*verify)(FILE *file, void const *data, wchar_t const *dashboard));
FILE *player_profile_open(char const *path);

#endif
