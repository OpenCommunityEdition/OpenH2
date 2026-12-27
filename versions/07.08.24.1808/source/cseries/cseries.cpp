/* ---------- headers */

#include "cseries/system_headers.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "main/levels.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/stack_walk_windows.h"
#include "cseries/threads.h"
#if defined(DEBUG) && defined(_XBOX)
#include "cseries/upload_debug.h"
#endif
#include "editor/editor_stubs.h"
#include "main/main.h"
#include "math/color_math.h"
#ifndef TAG_BUILD
/* Nothing here needs it: its 21 declarations bring the order of a few instructions in the game (docs/matching.md, "Declarations"). It is no evidence for an include of the original's. */
#include "memory/array.h"
#endif
#include "memory/byte_swapping.h"
#include "memory/crc.h"
#include "shell/shell.h"

/* ---------- constants */

enum
{
	MAXIMUM_MEMCPY_SIZE = 0x20000000,
	MAXIMUM_MEMMOVE_SIZE = 0x20000000,
	MAXIMUM_MEMSET_SIZE = 0x20000000,
	MAXIMUM_MEMCMP_SIZE = 0x20000000,
	MAXIMUM_STRING_SIZE = 0x40000,

	k_stack_size = 0x80000,
	k_stack_warning_size = 0x40000,
	k_stack_warning_reset_size = 0x8000
};

/* Addresses with this bit set are mapped to physical memory. */
#define PHYSICAL_ADDRESS_BIT 0x80000000

/* ---------- macros */

#define THIS_FILE "..\\cseries\\cseries.cpp"

/* ---------- prototypes */

#ifdef _XBOX
static e_language get_e_language_from_xbox_language(unsigned long xbox_language);
#endif

/* ---------- globals */

extern char const g_zero_buffer[256] = { 0 };

static char const *k_language_environment_variable = "BLAM_LANGUAGE";

char temporary[256];
#ifdef DEBUG
bool g_catch_exceptions = false;
/* c_flags_no_init raises an exception for invalid flags in place of an assertion. Nothing in the tools sets it: the name is a guess. */
bool g_invalid_flags_raise_exception = false;
#else
bool g_catch_exceptions = true;
#endif
#ifdef _XBOX
bool g_halt_on_stack_overflow = true;
#else
bool g_halt_on_stack_overflow = false;
#endif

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

static c_system_allocation system_allocation;
static c_normal_allocation normal_allocation;
static c_no_allocation no_allocation;

c_system_allocation *g_system_allocation = &system_allocation;
c_normal_allocation *g_normal_allocation = &normal_allocation;
c_no_allocation *g_no_allocation = &no_allocation;

#if defined(DEBUG) && defined(_XBOX)
static byte *g_stack_base = (byte *)NONE;
static bool g_stack_warning_triggered;
static byte *g_stack_limit;
static byte *g_stack_warning;
static byte *g_stack_warning_reset;
#endif

static bool g_current_language_valid;
#ifdef TAG_BUILD
/* Nothing in the tools sets this one: the name is a guess. */
bool g_raise_exception_on_assert;
#endif
static e_language g_current_language = _language_invalid;
static e_region g_current_region = _region_invalid;

/* ---------- private prototypes */

template<typename t_character> int csstricmp_template(t_character const *s1, t_character const *s2);
template<typename t_character> unsigned int csstrnlen_template(t_character const *s, unsigned int size);

/* ---------- code */

void cseries_initialize(void)
{
	stack_check_initialize();
	debug_memory_manager_initialize();
	threads_initialize();
	profile_initialize();
	profile_global_enable = false;
#ifdef _XBOX
	XMountSecondaryUtilityDrive();
#endif
}

void cseries_dispose(void)
{
	debug_memory_free_for_exit();
	threads_dispose();
}

#ifdef DEBUG
void display_assert(char const *information, char const *file, long line, bool fatal)
{
	/* Restored before the exception is raised, so that the crash handler sees the registers of the caller. */
	__asm pushad

	if (fatal && !is_debugger_present())
	{
		error(_error_log, "");
		stack_walk(1);
		editor_save_progress();
	}

	error(_error_log, "");

	if (!is_debugger_present())
	{
		error(_error_log, "%s", shell_get_version());
		error(_error_log, "%s at %s,#%d", fatal ? "### ASSERTION FAILED: " : "### RUNTIME WARNING: ", file, line);

		if (information)
		{
			error(_error_log, "  %s", information);
		}
	}
	else
	{
		error(_error_log, "%s(%d): %s: %s", file, line, fatal ? "ASSERT" : "WARNING", information ? information : "");
	}

#ifdef TAG_BUILD
	if (g_raise_exception_on_assert)
	{
		__asm popad

		RaiseException(0xC0000001, 0, 0, NULL); // STATUS_UNSUCCESSFUL
	}
#endif

	if (fatal)
	{
		call_fatal_error_callbacks();
	}

	if (fatal && !is_debugger_present())
	{
		__asm popad

		RaiseException(STACK_DUMP_EXCEPTION_CODE, 0, 0, NULL);
#ifndef _XBOX
		main_halt_and_catch_fire();
#endif
		handle_fatal_error(NONE, information);
	}
	else
	{
		__asm popad
	}
}
#endif

#ifdef TAG_BUILD
/* The tools have no crash screen. */
void main_halt_and_catch_fire(void)
{
}
#endif

#ifdef DEBUG
#undef memcpy
#undef memmove
#undef memset

void *csmemcpy(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 327, size==0 || (destination && source));
	match_assert(THIS_FILE, 328, size>=0 && size<MAXIMUM_MEMCPY_SIZE);
	match_assert(THIS_FILE, 329, (byte *)source+size<=(byte *)destination || (byte *)destination+size<=(byte *)source);

	return memcpy(destination, source, size);
}

void *csmemmove(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 340, size==0 || (destination && source));
	match_assert(THIS_FILE, 341, size>=0 && size<=MAXIMUM_MEMMOVE_SIZE);

	return memmove(destination, source, size);
}

void memmove_guarded(void *destination, void const *source, unsigned int size, void *bounds_start, unsigned int bounds_size)
{
	match_assert(THIS_FILE, 354, size >= 0);
	match_assert(THIS_FILE, 355, bounds_size >= 0);

	if (size > 0)
	{
		byte *write_start = (byte *)destination;
		byte *write_end = write_start + size - 1;
		byte *bounds_lower = (byte *)bounds_start;
		byte *bounds_upper = bounds_lower + bounds_size - 1;

		match_assert(THIS_FILE, 365, bounds_upper >= bounds_lower);
		match_assert(THIS_FILE, 366, bounds_size > 0);
		match_assert(THIS_FILE, 367, (write_start >= bounds_lower) && (write_start <= bounds_upper));
		match_assert(THIS_FILE, 368, (write_end >= bounds_lower) && (write_end <= bounds_upper));

		memmove(destination, source, size);
	}
}
#endif

#ifdef DEBUG
#undef memcmp

void *csmemset(void *destination, int c, unsigned int size)
{
	match_assert(THIS_FILE, 392, size==0 || destination);
	match_assert(THIS_FILE, 393, size>=0 && size<=MAXIMUM_MEMSET_SIZE);

	return memset(destination, c, size);
}

int csmemcmp(void const *p1, void const *p2, unsigned int size)
{
	match_assert(THIS_FILE, 404, size==0 || (p1 && p2));
	match_assert(THIS_FILE, 405, size>=0 && size<=MAXIMUM_MEMCMP_SIZE);

	return memcmp(p1, p2, size);
}
#endif

int csstricmp(char const *s1, char const *s2)
{
	return csstricmp_template(s1, s2);
}

int csstricmp(__wchar_t const *s1, __wchar_t const *s2)
{
	return csstricmp_template((wchar_t const *)s1, (wchar_t const *)s2);
}

int csstricmp(wchar_t const *s1, wchar_t const *s2)
{
	return csstricmp_template(s1, s2);
}

template<typename t_character>
int csstricmp_template(t_character const *s1, t_character const *s2)
{
	int i;

	match_assert(THIS_FILE, 419, s1 && s2);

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

	match_assert(THIS_FILE, 456, s1 && s2);

	for (i = 0; ; i++)
	{
		if (i == count)
		{
			i = 0;
			break;
		}
		else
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
	match_assert(THIS_FILE, 519, s1 && s2);
	match_assert(THIS_FILE, 520, size>0 && size<MAXIMUM_STRING_SIZE);

	errno_t result = strncpy_s(s1, size, s2, _TRUNCATE);

	return s1;
}

char *csstrnzcpy(char *s1, unsigned int size, char const *s2, unsigned int count)
{
	match_assert(THIS_FILE, 536, s1 && s2);
	match_assert(THIS_FILE, 537, size>0 && size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 538, count>0 && count<MAXIMUM_STRING_SIZE);

	errno_t result = strncpy_s(s1, size, s2, count);

	return s1;
}

wchar_t *csstrnzcpy(wchar_t *s1, wchar_t const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 549, s1 && s2);
	match_assert(THIS_FILE, 550, size>0 && size<MAXIMUM_STRING_SIZE);

	errno_t result = wcsncpy_s(s1, size, s2, _TRUNCATE);

	return s1;
}

wchar_t *csstrnzcpy(wchar_t *s1, unsigned int size, wchar_t const *s2, unsigned int count)
{
	match_assert(THIS_FILE, 566, s1 && s2);
	match_assert(THIS_FILE, 567, size>0 && size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 568, count>0 && count<MAXIMUM_STRING_SIZE);

	errno_t result = wcsncpy_s(s1, size, s2, count);

	return s1;
}

char *csstrnzcat(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 583, s1 && s2);
	match_assert(THIS_FILE, 584, size>0 && size<MAXIMUM_STRING_SIZE);

	strncat_s(s1, size, s2, _TRUNCATE);

	return s1;
}

wchar_t *csstrnzcat(wchar_t *s1, wchar_t const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 599, s1 && s2);
	match_assert(THIS_FILE, 600, size>0 && size<MAXIMUM_STRING_SIZE);

	wcsncat_s(s1, size, s2, _TRUNCATE);

	return s1;
}

template<typename t_character>
unsigned int csstrnlen_template(t_character const *s, unsigned int size)
{
	unsigned int length = 0;

	match_assert(THIS_FILE, 614, s);
	match_assert(THIS_FILE, 615, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (length < size && *s++)
	{
		length++;
	}

	return length;
}

unsigned int csstrnlen(char const *s, unsigned int size)
{
	return csstrnlen_template(s, size);
}

unsigned int csstrnlen(wchar_t const *s, unsigned int size)
{
	return csstrnlen_template(s, size);
}

char *csstrnupr(char *s, unsigned int size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 630, s);
	match_assert(THIS_FILE, 631, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = toupper(*ptr);
		ptr++;
	}

	return s;
}

#ifdef TAG_BUILD
wchar_t *csstrnupr(wchar_t *s, unsigned int size)
{
	wchar_t *ptr = s;

	match_assert(THIS_FILE, 644, s);
	match_assert(THIS_FILE, 645, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = towupper(*ptr);
		ptr++;
	}

	return s;
}
#else
csstr_character *csstrnupr(csstr_character *s, unsigned int size)
{
	csstr_character *ptr = s;

	match_assert(THIS_FILE, 644, s);
	match_assert(THIS_FILE, 645, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = toupper(*ptr);
		ptr++;
	}

	return s;
}
#endif

char *csstrnlwr(char *s, unsigned int size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 658, s);
	match_assert(THIS_FILE, 659, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		char character = *ptr;

		if (*ptr >= 'A' && *ptr <= 'Z')
		{
			character -= 'A';
			character += 'a';
		}

		*ptr = character;
		ptr++;
	}

	return s;
}

char *csstrtok(char *s, char const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data)
{
	match_assert(THIS_FILE, 690, data);
	match_assert(THIS_FILE, 691, delimiters);

	char *next_string = s == NULL ? data->next_string : s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += strspn(next_string, delimiters);
		match_assert(THIS_FILE, 699, next_string);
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

#ifdef TAG_BUILD
__wchar_t *csstrtok(__wchar_t *s, __wchar_t const *delimiters, bool skip_multiple_delimiters, csstrtok_native_wide_data *data)
{
	match_assert(THIS_FILE, 735, data);
	match_assert(THIS_FILE, 736, delimiters);

	wchar_t *next_string = (wchar_t *)(s == NULL ? data->next_string : s);

	if (skip_multiple_delimiters && next_string)
	{
		next_string += wcsspn(next_string, (wchar_t const *)delimiters);
		match_assert(THIS_FILE, 744, next_string);
		if (*next_string == '\0')
		{
			next_string = NULL;
		}
	}

	wchar_t *result = next_string;

	if (next_string)
	{
		next_string = wcspbrk(next_string, (wchar_t const *)delimiters);
		if (next_string)
		{
			*next_string++ = '\0';
		}
	}

	data->next_string = (__wchar_t *)next_string;

	return (__wchar_t *)result;
}
#else
csstr_character *csstrtok(csstr_character *s, csstr_character const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data)
{
	match_assert(THIS_FILE, 735, data);
	match_assert(THIS_FILE, 736, delimiters);

	char *next_string = s == NULL ? data->next_string : (char *)s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += strspn(next_string, (char const *)delimiters);
		match_assert(THIS_FILE, 744, next_string);
		if (*next_string == '\0')
		{
			next_string = NULL;
		}
	}

	char *result = next_string;

	if (next_string)
	{
		next_string = strpbrk(next_string, (char const *)delimiters);
		if (next_string)
		{
			*next_string++ = '\0';
		}
	}

	data->next_string = next_string;

	return (csstr_character *)result;
}
#endif

wchar_t *csstrtok(wchar_t *s, wchar_t const *delimiters, bool skip_multiple_delimiters, csstrtok_wide_data *data)
{
	match_assert(THIS_FILE, 780, data);
	match_assert(THIS_FILE, 781, delimiters);

	wchar_t *next_string = s == NULL ? data->next_string : s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += wcsspn(next_string, delimiters);
		match_assert(THIS_FILE, 789, next_string);
		if (*next_string == '\0')
		{
			next_string = NULL;
		}
	}

	wchar_t *result = next_string;

	if (next_string)
	{
		next_string = wcspbrk(next_string, delimiters);
		if (next_string)
		{
			*next_string++ = '\0';
		}
	}

	data->next_string = next_string;

	return result;
}

#ifndef TAG_BUILD
int csstricmp(csstr_character const *s1, csstr_character const *s2)
{
	return csstricmp_template((char const *)s1, (char const *)s2);
}
#endif

char *csnzprintf(char *buffer, unsigned int size, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, size, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzprintf(wchar_t *buffer, unsigned int size, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, size, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzprintf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, buffer_size, size, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzprintf(wchar_t *buffer, unsigned int buffer_size, unsigned int size, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, buffer_size, size, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzappendf(char *buffer, unsigned int size, char const *format, ...)
{
	va_list arglist;
	long current_length = strlen(buffer);

	match_assert(THIS_FILE, 887, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzappendf(wchar_t *buffer, unsigned int size, wchar_t const *format, ...)
{
	va_list arglist;
	long current_length = wcslen(buffer);

	match_assert(THIS_FILE, 905, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzappendf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, ...)
{
	va_list arglist;
	long current_length = strlen(buffer);

	match_assert(THIS_FILE, 926, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, buffer_size - current_length, size == _TRUNCATE ? _TRUNCATE : size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

int __cdecl cvsnzprintf(char *buffer, unsigned int size, char const *format, char *arglist)
{
	match_assert(THIS_FILE, 943, buffer);
	match_assert(THIS_FILE, 944, format);
	match_assert(THIS_FILE, 945, size > 0);

	int chars_written = _vsnprintf_s(buffer, size, _TRUNCATE, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(wchar_t *buffer, unsigned int size, wchar_t const *format, char *arglist)
{
	match_assert(THIS_FILE, 960, buffer);
	match_assert(THIS_FILE, 961, format);
	match_assert(THIS_FILE, 962, size > 0);

	int chars_written = _vsnwprintf_s(buffer, size, _TRUNCATE, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, char *arglist)
{
	match_assert(THIS_FILE, 998, buffer);
	match_assert(THIS_FILE, 999, format);
	match_assert(THIS_FILE, 1000, size > 0);

	int chars_written = _vsnprintf_s(buffer, buffer_size, size, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(wchar_t *buffer, unsigned int buffer_size, unsigned int size, wchar_t const *format, char *arglist)
{
	match_assert(THIS_FILE, 1017, buffer);
	match_assert(THIS_FILE, 1018, format);
	match_assert(THIS_FILE, 1019, size > 0);

	int chars_written = _vsnwprintf_s(buffer, buffer_size, size, format, arglist);

	return chars_written;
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
#undef strcmp
#undef strlen
#undef strncmp
#undef strncpy

int strcmp_debug(char const *s1, char const *s2)
{
	match_assert(THIS_FILE, 1136, s1 && s2);

	return strcmp(s1, s2);
}

char *strncat_debug(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 781, s1 && s2);
	match_assert(THIS_FILE, 782, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncat(s1, s2, size);
}

int strncmp_debug(char const *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 1160, s1 && s2);
	match_assert(THIS_FILE, 1161, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncmp(s1, s2, size);
}

char *strncpy_debug(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 1173, s1 && s2);
	match_assert(THIS_FILE, 1174, size>=0 && size<MAXIMUM_STRING_SIZE);

	strncpy_s(s1, size, s2, size);

	return s1;
}

unsigned int strlen_debug(char const *s)
{
	match_assert(THIS_FILE, 1186, s);

	unsigned int length = strlen(s);
	match_assert(THIS_FILE, 1188, length>=0 && length<MAXIMUM_STRING_SIZE);

	return length;
}

char *strtok_debug(char *s, char const *delimiters)
{
	match_assert(THIS_FILE, 829, delimiters);

	return strtok(s, delimiters);
}
#endif

void memory_set_protection(void *address, long size, e_memory_protection protection)
{
#ifdef _XBOX
	bool physical = ((dword)address & PHYSICAL_ADDRESS_BIT) == PHYSICAL_ADDRESS_BIT;
#endif

	match_assert(THIS_FILE, 1231, size >= 0);

	if (size <= 0)
	{
		return;
	}
	else
	{
		match_assert(THIS_FILE, 1238, (((long) address) & k_physical_memory_page_mask) == 0);
		match_assert(THIS_FILE, 1239, (size & k_physical_memory_page_mask) == 0);

#ifdef _XBOX
		if (physical)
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
			BOOL success;
			dword virtual_protection;
			dword ignored;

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

			success = VirtualProtect(address, size, virtual_protection, &ignored);
			match_vassert(THIS_FILE, 1280, success, "VirtualProtect failed");
		}
	}
}

void *c_system_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
#ifdef DEBUG
	return system_malloc_tracked(size, file, line, type, subtype, name);
#else
	return system_malloc(size);
#endif
}

void c_system_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
#ifdef DEBUG
	system_free_tracked(pointer, file, line);
#else
	system_free(pointer);
#endif
}

void *c_normal_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return debug_malloc(size, 0, file, line, type, subtype, name);
}

void c_normal_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
	debug_free(pointer, file, line);
}

void *c_no_allocation::ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	match_vassert(THIS_FILE, 1371, false, "no allocation allocator called");

	return NULL;
}

void c_no_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
}

e_language get_current_language(void)
{
	if (g_current_language_valid)
	{
		return g_current_language;
	}

	word language_id = GetUserDefaultLangID();
	word primary_language_id = PRIMARYLANGID(language_id);

	switch (primary_language_id)
	{
	case LANG_JAPANESE:
		g_current_language = _language_japanese;
		break;
	case LANG_GERMAN:
		g_current_language = _language_german;
		break;
	case LANG_FRENCH:
		g_current_language = _language_french;
		break;
	case LANG_SPANISH:
		g_current_language = _language_spanish;
		break;
	case LANG_ITALIAN:
		g_current_language = _language_italian;
		break;
	case LANG_KOREAN:
		g_current_language = _language_korean;
		break;
	case LANG_CHINESE:
		g_current_language = _language_traditional_chinese;
		break;
	default:
		g_current_language = _language_english;
		break;
	}

	char lang_var[3];
	size_t lang_var_size;

	if (getenv_s(&lang_var_size, lang_var, sizeof(lang_var), k_language_environment_variable) == 0 && lang_var_size > 0)
	{
		int language = atoi(lang_var);

		if (language < 0 || language >= k_language_count)
		{
			language = _language_english;
		}

		g_current_language = (e_language)language;
	}

	g_current_language_valid = true;

	return g_current_language;
}

#ifdef _XBOX
static e_language get_e_language_from_xbox_language(unsigned long xbox_language)
{
	e_language language;

	switch (xbox_language)
	{
	case XC_LANGUAGE_ENGLISH:
		language = _language_english;
		break;
	case XC_LANGUAGE_JAPANESE:
		language = _language_japanese;
		break;
	case XC_LANGUAGE_GERMAN:
		language = _language_german;
		break;
	case XC_LANGUAGE_FRENCH:
		language = _language_french;
		break;
	case XC_LANGUAGE_SPANISH:
		language = _language_spanish;
		break;
	case XC_LANGUAGE_ITALIAN:
		language = _language_italian;
		break;
	case XC_LANGUAGE_KOREAN:
		language = _language_korean;
		break;
	case XC_LANGUAGE_TCHINESE:
		language = _language_traditional_chinese;
		break;
	case XC_LANGUAGE_PORTUGUESE:
		language = _language_english;
		break;
	default:
		language = _language_english;
		break;
	}

	return language;
}
#endif

char const *get_language_suffix(e_language language)
{
	struct
	{
		e_language language;
		char const *suffix;
	} language_table[] =
	{
		{ _language_english, "" },
		{ _language_japanese, "jpn" },
		{ _language_german, "de" },
		{ _language_french, "fr" },
		{ _language_spanish, "sp" },
		{ _language_italian, "it" },
		{ _language_korean, "kor" },
		{ _language_traditional_chinese, "cht" },
		{ _language_portuguese, "pt" }
	};
	char const *result = "";

	for (long i = 0; i < NUMBEROF(language_table); i++)
	{
		if (language_table[i].language == language)
		{
			result = language_table[i].suffix;
			break;
		}
	}

	return result;
}

char const *get_current_language_suffix(void)
{
	e_language current_language = get_current_language();
	char const *result = get_language_suffix(current_language);

	return result;
}

wchar_t const *get_language_display_name(e_language language)
{
	wchar_t const *result = L"";
	struct
	{
		e_language language;
		wchar_t const *name;
	} language_table[] =
	{
		{ _language_english, L"english" },
		{ _language_japanese, L"japanese" },
		{ _language_german, L"german" },
		{ _language_french, L"french" },
		{ _language_spanish, L"spanish" },
		{ _language_italian, L"italian" },
		{ _language_korean, L"korean" },
		{ _language_traditional_chinese, L"chinese" },
		{ _language_portuguese, L"portuguese" }
	};

	for (long i = 0; i < NUMBEROF(language_table); i++)
	{
		if (language_table[i].language == language)
		{
			result = language_table[i].name;
		}
	}

	return result;
}

void get_localized_data_directory_name(e_language language, char *buffer, long count)
{
	csstrnzcpy(buffer, "", count);
	csstrnzcat(buffer, "data", count);

	char const *suffix = get_language_suffix(language);
	if (*suffix != '\0')
	{
		csstrnzcat(buffer, "_", count);
		csstrnzcat(buffer, suffix, count);
	}
}

e_region get_current_region(void)
{
	if (g_current_region == _region_invalid)
	{
#ifdef _XBOX
		g_current_region = get_e_region_from_xbox_region(XGetGameRegion());
#else
		g_current_region = _region_north_america;
#endif
	}

	return g_current_region;
}

unsigned long get_xbox_region_from_e_region(e_region region)
{
	unsigned long xbox_region = 0;

#ifdef _XBOX
	switch (region)
	{
	case _region_north_america:
		xbox_region = XC_GAME_REGION_NA;
		break;
	case _region_japan:
		xbox_region = XC_GAME_REGION_JAPAN;
		break;
	case _region_rest_of_world:
		xbox_region = XC_GAME_REGION_RESTOFWORLD;
		break;
	case _region_manufacturing:
		xbox_region = XC_GAME_REGION_MANUFACTURING;
		break;
	}
#endif

	return xbox_region;
}

e_region get_e_region_from_xbox_region(unsigned long xbox_region)
{
	e_region region = _region_north_america;

#ifdef _XBOX
	switch (xbox_region)
	{
	case XC_GAME_REGION_NA:
		region = _region_north_america;
		break;
	case XC_GAME_REGION_JAPAN:
		region = _region_japan;
		break;
	case XC_GAME_REGION_RESTOFWORLD:
		region = _region_rest_of_world;
		break;
	case XC_GAME_REGION_MANUFACTURING:
		region = _region_manufacturing;
		break;
	}
#endif

	return region;
}

#if defined(DEBUG) && defined(_XBOX)

void stack_check_initialize(void)
{
	byte stack_marker;

	g_stack_base = (byte *)(((dword)&stack_marker + k_physical_memory_page_mask) & ~k_physical_memory_page_mask);
	g_stack_limit = g_stack_base - k_stack_size;
	g_stack_warning = g_stack_base - k_stack_warning_size;
	g_stack_warning_reset = g_stack_warning + k_stack_warning_reset_size;
	g_stack_warning_triggered = false;
}

void stack_check_trigger(byte *caller, long bytes_exceeded, long bytes_requested)
{
	long const k_maximum_callers = 20;
	static byte *callers[k_maximum_callers];
	static long caller_count = 0;

	if (caller_count < k_maximum_callers)
	{
		bool found = false;

		for (long i = 0; i < k_maximum_callers; i++)
		{
			if (callers[i] == caller)
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			error(_error_log, "STACK CHECK FAILED: stack exceeded by %d bytes, caller requesting %d bytes", bytes_exceeded, bytes_requested);
			stack_walk(4);
			callers[caller_count] = caller;
			caller_count++;

			bool halt_on_overflow = true;
			if (!g_halt_on_stack_overflow)
			{
				halt_on_overflow = false;
			}

			if (halt_on_overflow)
			{
				create_and_upload_bug_files_auto_name(true);
				system_exit(NONE);
			}
		}
	}
}

byte *check_stack(byte *caller, byte *stack_pointer, unsigned long size)
{
	static long checking = 0;
	byte *new_stack_pointer = stack_pointer - size;

	/* Other threads have stacks of their own. */
	if (stack_pointer <= g_stack_base && stack_pointer >= g_stack_limit && checking == 0)
	{
		if (!g_stack_warning_triggered)
		{
			if (new_stack_pointer < g_stack_warning)
			{
				g_stack_warning_triggered = true;
				checking = 1;
				stack_check_trigger(caller, g_stack_warning - new_stack_pointer, size);
				checking = 0;
			}
		}
		else if (new_stack_pointer >= g_stack_warning_reset)
		{
			g_stack_warning_triggered = false;
		}
	}

	return new_stack_pointer;
}

/* The compiler calls this at the start of every function with a large frame. The size of the frame is in eax. */
extern "C" __declspec(naked) void _chkstk(void)
{
	__asm
	{
		push ebp
		mov ebp, esp
		push ebx
		push ecx
		push edx
		push edi
		push esi

		// check_stack(return address, stack pointer of the caller, size)
		push eax
		mov eax, esp
		add eax, 0x20
		push eax
		sub eax, 4
		mov eax, [eax]
		push eax
		call check_stack
		add esp, 12

		pop esi
		pop edi
		pop edx
		pop ecx
		pop ebx
		pop ebp

		// move to the new stack and return
		xchg esp, eax
		mov eax, [eax]
		push eax
		ret
	}
}

#endif
