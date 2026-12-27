/* ---------- headers */

#include "cseries/system_headers.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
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

#define THIS_FILE "\\halo2\\source\\cseries\\cseries.cpp"

/* ---------- prototypes */

#ifdef _XBOX
static e_language get_e_language_from_xbox_language(unsigned long xbox_language);
#endif

/* ---------- globals */

extern char const g_zero_buffer[256] = { 0 };

char temporary[256];
#ifdef DEBUG
bool g_catch_exceptions = false;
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

static e_language g_current_language = _language_invalid;
static e_region g_current_region = _region_invalid;

/* ---------- code */

void cseries_initialize(void)
{
	stack_check_initialize();
	debug_memory_manager_initialize();
	threads_initialize();
#ifndef OPENH2_NATIVE
	/* port: Shipping skips Profile counter calibration. */
	profile_initialize();
#endif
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

#ifdef DEBUG
#undef memcpy
#undef memmove
#undef memset

void *csmemcpy(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 301, size==0 || (destination && source));
	match_assert(THIS_FILE, 302, size>=0 && size<MAXIMUM_MEMCPY_SIZE);
	match_assert(THIS_FILE, 303, (byte *)source+size<=(byte *)destination || (byte *)destination+size<=(byte *)source);

	return memcpy(destination, source, size);
}

void *csmemmove(void *destination, void const *source, unsigned int size)
{
	match_assert(THIS_FILE, 314, size==0 || (destination && source));
	match_assert(THIS_FILE, 315, size>=0 && size<=MAXIMUM_MEMMOVE_SIZE);

	return memmove(destination, source, size);
}

void memmove_guarded(void *destination, void const *source, unsigned int size, void *bounds_start, unsigned int bounds_size)
{
	match_assert(THIS_FILE, 328, size >= 0);
	match_assert(THIS_FILE, 329, bounds_size >= 0);

	if (size > 0)
	{
		byte *write_start = (byte *)destination;
		byte *write_end = write_start + size - 1;
		byte *bounds_lower = (byte *)bounds_start;
		byte *bounds_upper = bounds_lower + bounds_size - 1;

		match_assert(THIS_FILE, 339, bounds_upper >= bounds_lower);
		match_assert(THIS_FILE, 340, bounds_size > 0);
		match_assert(THIS_FILE, 341, (write_start >= bounds_lower) && (write_start <= bounds_upper));
		match_assert(THIS_FILE, 342, (write_end >= bounds_lower) && (write_end <= bounds_upper));

		memmove(destination, source, size);
	}
}
#endif

#ifdef DEBUG
#undef memcmp

void *csmemset(void *buffer, int c, unsigned int size)
{
	match_assert(THIS_FILE, 357, size==0 || buffer);
	match_assert(THIS_FILE, 358, size>=0 && size<=MAXIMUM_MEMSET_SIZE);

	return memset(buffer, c, size);
}

int csmemcmp(void const *p1, void const *p2, unsigned int size)
{
	match_assert(THIS_FILE, 369, size==0 || (p1 && p2));
	match_assert(THIS_FILE, 370, size>=0 && size<=MAXIMUM_MEMCMP_SIZE);

	return memcmp(p1, p2, size);
}
#endif

int csstricmp(char const *s1, char const *s2)
{
	int i;

	match_assert(THIS_FILE, 384, s1 && s2);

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

	match_assert(THIS_FILE, 418, s1 && s2);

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
	match_assert(THIS_FILE, 481, s1 && s2);
	match_assert(THIS_FILE, 482, size>0 && size<MAXIMUM_STRING_SIZE);

	char *result = strncpy_debug(s1, s2, size);
	s1[size - 1] = '\0';

	return result;
}

char *csstrnzcat(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 498, s1 && s2);
	match_assert(THIS_FILE, 499, size>0 && size<MAXIMUM_STRING_SIZE);

	unsigned int length = csstrnlen(s1, size);
	char *result = strncpy_debug(s1 + length, s2, size - length);
	s1[size - 1] = '\0';

	return result;
}

unsigned int csstrnlen(char const *s, unsigned int size)
{
	unsigned int length = 0;

	match_assert(THIS_FILE, 514, s);
	match_assert(THIS_FILE, 515, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (length < size && *s++ != '\0')
	{
		length++;
	}

	return length;
}

char *csstrnupr(char *s, unsigned int size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 528, s);
	match_assert(THIS_FILE, 529, size>=0 && size<MAXIMUM_STRING_SIZE);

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

	match_assert(THIS_FILE, 542, s);
	match_assert(THIS_FILE, 543, size>=0 && size<MAXIMUM_STRING_SIZE);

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
	match_assert(THIS_FILE, 574, data);
	match_assert(THIS_FILE, 575, delimiters);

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

char *csnzprintf(char *buffer, unsigned int size, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, size, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzappendf(char *buffer, unsigned int size, char const *format, ...)
{
	long current_length = strlen(buffer);
	va_list arglist;

	match_assert(THIS_FILE, 633, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

int __cdecl cvsnzprintf(char *buffer, unsigned int size, char const *format, char *arglist)
{
	match_assert(THIS_FILE, 650, buffer);
	match_assert(THIS_FILE, 651, format);
	match_assert(THIS_FILE, 652, size > 0);

	int chars_written = _vsnprintf(buffer, size - 1, format, arglist);
	buffer[size - 1] = '\0';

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
	match_assert(THIS_FILE, 770, s1 && s2);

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
	match_assert(THIS_FILE, 793, s1 && s2);
	match_assert(THIS_FILE, 794, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncmp(s1, s2, size);
}

char *strncpy_debug(char *s1, char const *s2, unsigned int size)
{
	match_assert(THIS_FILE, 805, s1 && s2);
	match_assert(THIS_FILE, 806, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncpy(s1, s2, size);
}

unsigned int strlen_debug(char const *s)
{
	match_assert(THIS_FILE, 817, s);

	unsigned int length = strlen(s);
	match_assert(THIS_FILE, 819, length>=0 && length<MAXIMUM_STRING_SIZE);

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

	match_assert(THIS_FILE, 862, size >= 0);

	if (size <= 0)
	{
		return;
	}

	match_assert(THIS_FILE, 869, (((long) address) & k_physical_memory_page_mask) == 0);
	match_assert(THIS_FILE, 870, (size & k_physical_memory_page_mask) == 0);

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
		match_vassert(THIS_FILE, 911, success, "VirtualProtect failed");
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
	match_vassert(THIS_FILE, 1002, false, "no allocation allocator called");

	return NULL;
}

void c_no_allocation::DEALLOCATE(void *pointer, char const *file, long line)
{
}

e_language get_current_language(void)
{
	if (g_current_language == _language_invalid)
	{
#ifdef _XBOX
		g_current_language = get_e_language_from_xbox_language(XGetLanguage());
#else
		g_current_language = _language_english;
#endif
	}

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

char const *get_language_display_name(e_language language)
{
	char const *result = "";
	struct
	{
		e_language language;
		char const *name;
	} language_table[] =
	{
		{ _language_english, "english" },
		{ _language_japanese, "japanese" },
		{ _language_german, "german" },
		{ _language_french, "french" },
		{ _language_spanish, "spanish" },
		{ _language_italian, "italian" },
		{ _language_korean, "korean" },
		{ _language_traditional_chinese, "chinese" },
		{ _language_portuguese, "portuguese" }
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
