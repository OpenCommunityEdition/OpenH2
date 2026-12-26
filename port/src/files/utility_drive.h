#ifndef __UTILITY_DRIVE_H__
#define __UTILITY_DRIVE_H__
#pragma once

#include <stdio.h>

/* ---------- types */

/* Paths and capacities come from sep27's map file table. */
enum { k_utility_slot_count = 6 };

struct s_utility_slot
{
	char path[32];
	unsigned long capacity;
};

/* ---------- prototypes */

/* Supply an existing private directory for this DVD before starting I/O. */
bool utility_drives_mount(char const *directory, s_utility_slot const (&slots)[k_utility_slot_count]);
bool XMountSecondaryUtilityDrive(void);
void utility_drives_unmount(void);
FILE *utility_file_open(char const *path, unsigned long *capacity, unsigned long *size);
FILE *utility_preferences_open(unsigned long *size);
FILE *utility_key_open(bool create);
bool utility_file_delete(char const *path);
bool utility_file_resize(FILE *file, unsigned long size);
bool utility_file_flush(FILE *file);

#endif
