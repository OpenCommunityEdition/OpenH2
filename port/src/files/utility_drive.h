#ifndef __UTILITY_DRIVE_H__
#define __UTILITY_DRIVE_H__
#pragma once

#include <stdio.h>

/* ---------- types */

/* Paths and capacities follow the TU and sep27 map file tables. */
enum { k_utility_slot_count = 6 };

struct s_utility_slot
{
	char path[32];
	unsigned long capacity;
};

/* One table and the ten possible files in the TU and sep27 font groups. */
enum { k_utility_font_slot_count = 11 };

struct s_utility_font
{
	char name[32];
	FILE *file;
	unsigned long capacity;
	unsigned long size;
	bool present;
	bool busy;
	bool failed;
};

extern s_utility_font utility_fonts[k_utility_font_slot_count];
extern bool utility_font_directory;

/* ---------- prototypes */

bool private_directory_valid(char const *directory);
bool private_file_exists(char const *name);
bool private_file_missing(char const *name);
FILE *private_file_open_read(char const *name);
FILE *private_file_open_read(char const *name, unsigned long *size);
FILE *private_file_lock(char const *name);
FILE *private_file_create(char const *name);
FILE *private_file_open_for_delete(char const *name);
bool private_file_delete(char const *name, FILE *file);
FILE *private_file_stage(char const *name, char **temporary);
bool private_file_finish(char const *name, char *temporary, FILE *file, bool replace, bool commit);
bool private_file_publish(char const *name, void const *data, size_t size, bool replace);
bool private_disk_space(char const *directory, unsigned long *cluster_size, unsigned long long *available,
	unsigned long long *total, unsigned long long *free_bytes);

/* An empty directory name selects temporary map and game state files. */
bool utility_drives_mount(char const *directory, s_utility_slot const (&slots)[k_utility_slot_count]);
bool XMountSecondaryUtilityDrive(void);
bool utility_saved_games_directory(char const *path);
void utility_drives_unmount(void);
FILE *utility_file_open(char const *path, unsigned long *capacity, unsigned long *size);
bool utility_file_close(FILE *file);
FILE *utility_game_state_open(char const *path, unsigned long *capacity, unsigned long *size);
FILE *utility_preferences_open(unsigned long *size);
bool utility_font_prepare(long index, char const *name, unsigned long capacity);
s_utility_font *utility_font_find(char const *path);
FILE *utility_key_open(bool create);
bool utility_file_delete(char const *path);
bool utility_file_resize(FILE *file, unsigned long size);
bool utility_file_flush(FILE *file);

#endif
