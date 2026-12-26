#ifndef __DVD_H__
#define __DVD_H__
#pragma once

/* ---------- headers */

#include <SDL3/SDL.h>

/* ---------- types */

struct s_dvd_file
{
	char path[256];
	Uint32 size;
	Sint64 offset;
};

/* ---------- prototypes */

bool dvd_open(char const *image);
void dvd_close(void);
long dvd_file_count(void);
s_dvd_file const *dvd_get_file(long index);
s_dvd_file const *dvd_find_file(char const *path);
bool dvd_read(char const *path, Uint32 offset, void *buffer, Uint32 size);

#endif
