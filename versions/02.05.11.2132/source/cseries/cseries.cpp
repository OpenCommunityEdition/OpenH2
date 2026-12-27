/* ---------- headers */

#include "cseries/cseries_platform.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/stack_walk_windows.h"
#include "cseries/threads.h"
#include "editor/editor_stubs.h"
#include "math/color_math.h"
#include "memory/byte_swapping.h"
#include "memory/crc.h"
#include "shell/shell.h"

/* ---------- constants */

enum
{
	MAXIMUM_MEMCPY_SIZE = 0x10000000,
	MAXIMUM_MEMMOVE_SIZE = 0x10000000,
	MAXIMUM_MEMSET_SIZE = 0x10000000,
	MAXIMUM_MEMCMP_SIZE = 0x10000000,
	MAXIMUM_STRING_SIZE = 0x4000
};

#ifdef _XBOX
/* Addresses with this bit set are mapped to physical memory. */
#define PHYSICAL_ADDRESS_BIT 0x80000000
#endif

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\cseries.cpp"
#ifdef _XBOX
#define BUILD_TIME "23:54:04"
#else
#define BUILD_APPLICATION "blamlib"
#define BUILD_TIME "23:53:33"
#endif

/* ---------- globals */

char temporary[256];

static real_argb_color const private_real_argb_colors[k_number_of_global_colors] =
{
	{ 1.0f, 1.0f, 1.0f, 1.0f }, // white
	{ 1.0f, 0.5f, 0.5f, 0.5f }, // grey
	{ 1.0f, 0.0f, 0.0f, 0.0f }, // black
	{ 1.0f, 1.0f, 0.0f, 0.0f }, // red
	{ 1.0f, 0.0f, 1.0f, 0.0f }, // green
	{ 1.0f, 0.0f, 0.0f, 1.0f }, // blue
	{ 1.0f, 0.0f, 1.0f, 1.0f }, // cyan
	{ 1.0f, 1.0f, 1.0f, 0.0f }, // yellow
	{ 1.0f, 1.0f, 0.0f, 1.0f }, // magenta
	{ 1.0f, 1.0f, 0.41f, 0.7f }, // pink
	{ 1.0f, 0.39f, 0.58f, 0.93f }, // lightblue
	{ 1.0f, 1.0f, 0.5f, 0.0f }, // orange
	{ 1.0f, 0.44f, 0.05f, 0.43f }, // purple
	{ 1.0f, 0.5f, 1.0f, 0.83f }, // aqua
	{ 1.0f, 0.0f, 0.39f, 0.0f }, // darkgreen
	{ 1.0f, 1.0f, 0.63f, 0.48f }, // salmon
	{ 1.0f, 0.81f, 0.13f, 0.56f }, // violet
};

real_argb_color const *global_real_argb_color_table = private_real_argb_colors;
long const global_real_argb_color_table_size = NUMBEROF(private_real_argb_colors);

real_argb_color const *global_real_argb_white = &private_real_argb_colors[_global_color_white];
real_argb_color const *global_real_argb_grey = &private_real_argb_colors[_global_color_grey];
real_argb_color const *global_real_argb_black = &private_real_argb_colors[_global_color_black];
real_argb_color const *global_real_argb_red = &private_real_argb_colors[_global_color_red];
real_argb_color const *global_real_argb_green = &private_real_argb_colors[_global_color_green];
real_argb_color const *global_real_argb_blue = &private_real_argb_colors[_global_color_blue];
real_argb_color const *global_real_argb_cyan = &private_real_argb_colors[_global_color_cyan];
real_argb_color const *global_real_argb_yellow = &private_real_argb_colors[_global_color_yellow];
real_argb_color const *global_real_argb_magenta = &private_real_argb_colors[_global_color_magenta];
real_argb_color const *global_real_argb_pink = &private_real_argb_colors[_global_color_pink];
real_argb_color const *global_real_argb_lightblue = &private_real_argb_colors[_global_color_lightblue];
real_argb_color const *global_real_argb_orange = &private_real_argb_colors[_global_color_orange];
real_argb_color const *global_real_argb_purple = &private_real_argb_colors[_global_color_purple];
real_argb_color const *global_real_argb_aqua = &private_real_argb_colors[_global_color_aqua];
real_argb_color const *global_real_argb_darkgreen = &private_real_argb_colors[_global_color_darkgreen];
real_argb_color const *global_real_argb_salmon = &private_real_argb_colors[_global_color_salmon];
real_argb_color const *global_real_argb_violet = &private_real_argb_colors[_global_color_violet];

real_rgb_color const *global_real_rgb_white = &private_real_argb_colors[_global_color_white].rgb;
real_rgb_color const *global_real_rgb_grey = &private_real_argb_colors[_global_color_grey].rgb;
real_rgb_color const *global_real_rgb_black = &private_real_argb_colors[_global_color_black].rgb;
real_rgb_color const *global_real_rgb_red = &private_real_argb_colors[_global_color_red].rgb;
real_rgb_color const *global_real_rgb_green = &private_real_argb_colors[_global_color_green].rgb;
real_rgb_color const *global_real_rgb_blue = &private_real_argb_colors[_global_color_blue].rgb;
real_rgb_color const *global_real_rgb_cyan = &private_real_argb_colors[_global_color_cyan].rgb;
real_rgb_color const *global_real_rgb_yellow = &private_real_argb_colors[_global_color_yellow].rgb;
real_rgb_color const *global_real_rgb_magenta = &private_real_argb_colors[_global_color_magenta].rgb;
real_rgb_color const *global_real_rgb_pink = &private_real_argb_colors[_global_color_pink].rgb;
real_rgb_color const *global_real_rgb_lightblue = &private_real_argb_colors[_global_color_lightblue].rgb;
real_rgb_color const *global_real_rgb_orange = &private_real_argb_colors[_global_color_orange].rgb;
real_rgb_color const *global_real_rgb_purple = &private_real_argb_colors[_global_color_purple].rgb;
real_rgb_color const *global_real_rgb_aqua = &private_real_argb_colors[_global_color_aqua].rgb;
real_rgb_color const *global_real_rgb_darkgreen = &private_real_argb_colors[_global_color_darkgreen].rgb;
real_rgb_color const *global_real_rgb_salmon = &private_real_argb_colors[_global_color_salmon].rgb;
real_rgb_color const *global_real_rgb_violet = &private_real_argb_colors[_global_color_violet].rgb;

/* ---------- code */

void cseries_initialize(void)
{
	debug_memory_manager_initialize();
	threads_initialize();
	profile_initialize();
	profile_global_enable = false;
}

void cseries_dispose(void)
{
	debug_memory_free_for_exit();
	debug_dump_memory();
	threads_dispose();
	debug_memory_manager_dispose();
}

#ifdef DEBUG
void display_assert(char const *information, char *file, long line, bool fatal)
{
	if (fatal && !is_debugger_present())
	{
		error(_error_delayed, "");
		stack_walk(1);
		editor_save_progress();
	}

	error(_error_delayed, "");

	if (!is_debugger_present())
	{
		error(_error_delayed, "%s", BUILD_VERSION_STRING);
		error(_error_delayed, "%s at %s,#%d", fatal ? "### ASSERTION FAILED: " : "### RUNTIME WARNING: ", file, line);

		if (information)
		{
			error(_error_delayed, "  %s", information);
		}
	}
	else
	{
		error(_error_delayed, "%s(%d): %s: %s", file, line, fatal ? "ASSERT" : "WARNING", information ? information : "");
	}

	if (fatal)
	{
		call_fatal_error_callbacks();
	}

	if (fatal && !is_debugger_present())
	{
		handle_fatal_error(NONE, information);
	}
}
#endif

#ifdef DEBUG
#undef memcpy
#undef memmove
#undef memset

void *csmemcpy(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 179, size==0 || (destination && source));
	match_assert(THIS_FILE, 180, size>=0 && size<MAXIMUM_MEMCPY_SIZE);
	match_assert(THIS_FILE, 181, (byte *)source+size<=(byte *)destination || (byte *)destination+size<=(byte *)source);

	return memcpy(destination, source, size);
}

void *csmemmove(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 192, size==0 || (destination && source));
	match_assert(THIS_FILE, 193, size>=0 && size<=MAXIMUM_MEMMOVE_SIZE);

	return memmove(destination, source, size);
}

void *csmemset(void *buffer, int c, unsigned int size)
{
	match_assert(THIS_FILE, 204, size==0 || buffer);
	match_assert(THIS_FILE, 205, size>=0 && size<=MAXIMUM_MEMSET_SIZE);

	return memset(buffer, c, size);
}

#undef memcmp

int csmemcmp(void const *p1, void const *p2, unsigned int size)
{
	match_assert(THIS_FILE, 216, size==0 || (p1 && p2));
	match_assert(THIS_FILE, 217, size>=0 && size<=MAXIMUM_MEMCMP_SIZE);

	return memcmp(p1, p2, size);
}
#endif

char *__cdecl csstrupr(char *s)
{
	unsigned char *ptr;

	for (ptr = (unsigned char *)s; *(char *)ptr != '\0'; ptr++)
	{
		*ptr = toupper(*ptr);
	}

	return s;
}

char *csstrlwr(char *s)
{
	unsigned char *ptr;

	for (ptr = (unsigned char *)s; *(char *)ptr != '\0'; ptr++)
	{
		*ptr = tolower(*ptr);
	}

	return s;
}

int csstricmp(char const *s1, char const *s2)
{
	int i;

	match_assert(THIS_FILE, 261, s1 && s2);

	for (i = 0; ; i++)
	{
		int a = towlower(s1[i]);
		int b = towlower(s2[i]);

		if (a == 0)
		{
			i = b != 0 ? -1 : 0;
			break;
		}
		else if (b == 0)
		{
			i = a != 0 ? 1 : 0;
			break;
		}
		else if (a != b)
		{
			i = a > b ? 1 : -1;
			break;
		}
	}

	return i;
}

int csstrnicmp(char const *s1, char const *s2, unsigned int count)
{
	unsigned int i;

	match_assert(THIS_FILE, 295, s1 && s2);

	for (i = 0; ; i++)
	{
		if (i == count)
		{
			i = 0;
			break;
		}

		int a = towlower(s1[i]);
		int b = towlower(s2[i]);

		if (a == 0)
		{
			i = b != 0 ? -1 : 0;
			break;
		}
		else if (b == 0)
		{
			i = a != 0 ? 1 : 0;
			break;
		}
		else if (a != b)
		{
			i = a > b ? 1 : -1;
			break;
		}
	}

	return i;
}

char *csstristr(char const *haystack, char const *needle)
{
	char c;
	char sc;
	unsigned int len;

	if ((c = *needle++) != '\0')
	{
		len = strlen(needle);

		do
		{
			do
			{
				if ((sc = *haystack++) == '\0')
				{
					return NULL;
				}
			} while (tolower(sc) != tolower(c));
		} while (csstrnicmp(haystack, needle, len) != 0);

		haystack--;
	}

	return (char *)haystack;
}

char *csstrnzcpy(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 358, s1 && s2);
	match_assert(THIS_FILE, 359, size>0 && size<MAXIMUM_STRING_SIZE);

	char *result = strncpy_debug(s1, s2, size);
	s1[size - 1] = '\0';

	return result;
}

char *csstrnzcat(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 375, s1 && s2);
	match_assert(THIS_FILE, 376, size>0 && size<MAXIMUM_STRING_SIZE);

	unsigned int length = csstrnlen(s1, size);
	char *result = strncpy_debug(s1 + length, s2, size - length);
	s1[size - 1] = '\0';

	return result;
}

unsigned int csstrnlen(char const *s, unsigned int size)
{
	unsigned int length = 0;

	match_assert(THIS_FILE, 391, s);
	match_assert(THIS_FILE, 392, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (length < size && *s++ != '\0')
	{
		length++;
	}

	return length;
}

char *csstrnupr(char *s, unsigned int size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 405, s);
	match_assert(THIS_FILE, 406, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = toupper(*ptr);
		ptr++;
	}

	return s;
}

char *csstrnlwr(char *s, unsigned int size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 419, s);
	match_assert(THIS_FILE, 420, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = tolower(*ptr);
		ptr++;
	}

	return s;
}

char *csstrtok(char *s, char const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data)
{
	match_assert(THIS_FILE, 438, data);
	match_assert(THIS_FILE, 439, delimiters);

	char *next_string = s == NULL ? data->next_string : s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += strspn(next_string, delimiters);
		if (*next_string == '\0')
		{
			next_string = NULL;
		}
	}

	char *result = next_string;

	if (next_string)
	{
		next_string = strpbrk(next_string, delimiters);
		if (next_string)
		{
			*next_string++ = '\0';
		}
	}

	data->next_string = next_string;

	return result;
}

char *csprintf(char *buffer, char const *format, ...)
{
	va_list arglist;

	match_assert(THIS_FILE, 479, buffer);
	match_assert(THIS_FILE, 480, format);

	va_start(arglist, format);
	vsprintf(buffer, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzprintf(char *buffer, unsigned int size, char const *format, ...)
{
	va_list arglist;

	match_assert(THIS_FILE, 497, buffer);
	match_assert(THIS_FILE, 498, format);
	match_assert(THIS_FILE, 499, size > 0);

	va_start(arglist, format);
	_vsnprintf(buffer, size - 1, format, arglist);
	va_end(arglist);
	buffer[size - 1] = '\0';

	return buffer;
}

char *csnzappendf(char *buffer, unsigned int size, char const *format, ...)
{
	va_list arglist;
	long current_length;

	match_assert(THIS_FILE, 519, buffer);
	match_assert(THIS_FILE, 520, format);
	match_assert(THIS_FILE, 521, size > 0);

	current_length = strlen(buffer);
	match_assert(THIS_FILE, 524, current_length>=0 && current_length<size);

	va_start(arglist, format);
	_vsnprintf(buffer + current_length, size - current_length - 1, format, arglist);
	va_end(arglist);
	buffer[size - 1] = '\0';

	return buffer;
}

unsigned long string_to_tag(char const *s)
{
	unsigned long tag = *(unsigned long const *)s;

	return SWAP4(tag);
}

char *tag_to_string(unsigned long t, char *s)
{
	t = SWAP4(t);
	*(unsigned long *)s = t;
	s[4] = '\0';

	return s;
}

unsigned long string_hash(char const *s)
{
	unsigned long hash;

	crc_new(&hash);
	crc_checksum_buffer(&hash, s, strlen(s));

	return hash;
}

/* From here on these are the functions of the C library. */
#ifdef DEBUG
#undef stricmp
#undef strcat
#undef strcmp
#undef strcpy
#undef strncat
#undef strncmp
#undef strncpy
#undef strlen
#undef strtok

char *strcat_debug(char *s1, char const *s2)
{
	match_assert(THIS_FILE, 576, s1 && s2);

	return strcat(s1, s2);
}

int strcmp_debug(char const *s1, char const *s2)
{
	match_assert(THIS_FILE, 586, s1 && s2);

	return strcmp(s1, s2);
}

char *strcpy_debug(char *destination, char const *source)
{
	long source_size = strlen_debug(source);

	match_assert(THIS_FILE, 598, source_size>=0 && source_size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 599, source+source_size<destination || destination+source_size<source);

	return strcpy(destination, source);
}

char *strncat_debug(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 610, s1 && s2);
	match_assert(THIS_FILE, 611, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncat(s1, s2, size);
}

int strncmp_debug(char const *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 622, s1 && s2);
	match_assert(THIS_FILE, 623, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncmp(s1, s2, size);
}

char *strncpy_debug(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 634, s1 && s2);
	match_assert(THIS_FILE, 635, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncpy(s1, s2, size);
}

unsigned int strlen_debug(char const *s)
{
	match_assert(THIS_FILE, 646, s);

	unsigned int length = strlen(s);
	match_assert(THIS_FILE, 648, length>=0 && length<MAXIMUM_STRING_SIZE);

	return length;
}

char *strtok_debug(char *s, char const *delimiters)
{
	match_assert(THIS_FILE, 658, delimiters);

	return strtok(s, delimiters);
}
#endif

void memory_set_protection(void *address, long size, e_memory_protection protection)
{
	long page_size_mask = k_physical_memory_page_mask;
#ifdef _XBOX
	bool is_physical_address = ((dword)address & PHYSICAL_ADDRESS_BIT) == PHYSICAL_ADDRESS_BIT;
#endif

	match_assert(THIS_FILE, 689, size >= 0);

	if (size <= 0)
	{
		return;
	}

	match_assert(THIS_FILE, 696, (((long) address) & page_size_mask) == 0);
	match_assert(THIS_FILE, 697, (size & page_size_mask) == 0);

#ifdef _XBOX
	if (is_physical_address)
	{
		dword physical_protection;

		switch (protection)
		{
		case _memory_protection_noaccess:
		case _memory_protection_readonly:
			physical_protection = PAGE_READONLY;
			break;
		case _memory_protection_readwrite:
			physical_protection = PAGE_READWRITE;
			break;
		}

		XPhysicalProtect(address, size, physical_protection);
	}
	else
#endif
	{
		dword virtual_protection;
		dword old_protection;

		switch (protection)
		{
		case _memory_protection_noaccess:
			virtual_protection = PAGE_READONLY;
			break;
		case _memory_protection_readonly:
			virtual_protection = PAGE_READONLY;
			break;
		case _memory_protection_readwrite:
			virtual_protection = PAGE_READWRITE;
			break;
		}

		BOOL success = VirtualProtect(address, size, virtual_protection, &old_protection);
		match_vassert(THIS_FILE, 738, success, "VirtualProtect failed");
	}
}
