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

/* The mount outlives all its workers. Nested calls share one recursive
   lock so a positional callback can hold it across seek and transfer. */
class c_dvd_lock
{
public:
	c_dvd_lock();
	~c_dvd_lock();
	c_dvd_lock(c_dvd_lock const &) = delete;
	c_dvd_lock &operator=(c_dvd_lock const &) = delete;

private:
	SDL_Mutex *mutex;
};

/* ---------- prototypes */

bool dvd_open(char const *image);
void dvd_close(void);
long dvd_file_count(void);
Uint64 dvd_creation_date(void);
s_dvd_file const *dvd_get_file(long index);
s_dvd_file const *dvd_find_file(char const *path);
bool dvd_read(char const *path, Uint32 offset, void *buffer, Uint32 size);
bool dvd_resource_matches(Uint8 *data, Uint32 size, Uint8 const (&sha256)[32]);

#endif
