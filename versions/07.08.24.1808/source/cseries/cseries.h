#ifndef __CSERIES_H__
#define __CSERIES_H__
#pragma once

/* the checks of the containers of the standard library have an empty loop at their end: the headers of 2007 defined this one so, those of Visual C++ 2005 as nothing */
#define __analysis_assume(expression) do { } while (0)

/* ---------- headers */

#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define NONE (-1)

#ifndef TRUE
#define FALSE 0
#define TRUE 1
#endif

#define UNSIGNED_CHAR_MAX 255
#define SHORT_MIN (-32768)

/* The original has these five as enumerators in every file: the tag blocks keep the text of their maximum with all macros replaced, and it has
these names. So many declarations more change the registers of functions in files that were matched without them, therefore only the files
that ask for it see them so (docs/matching.md). */
#ifdef LIMITS_ARE_ENUMERATORS
#undef LONG_MAX
enum
{
	SHORT_MAX = 32767,
	UNSIGNED_SHORT_MAX = 65535,
	LONG_MAX = 2147483647,
	LONG_BITS = 32,
	LONG_BITS_BITS = 5
};
#else
#define SHORT_MAX 32767
#define UNSIGNED_SHORT_MAX 65535
#define LONG_BITS 32
#define LONG_BITS_BITS 5
#endif
#define UNSIGNED_LONG_MAX 0xFFFFFFFF

enum
{
	k_unsigned_short_max = UNSIGNED_SHORT_MAX,

	k_physical_memory_page_size = 0x1000,
	k_physical_memory_page_mask = k_physical_memory_page_size - 1
};

enum e_memory_protection
{
	_memory_protection_noaccess = 0,
	_memory_protection_readonly,
	_memory_protection_readwrite
};

#ifndef NULL
#define NULL 0
#endif

/* ---------- types */

typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;

typedef float real;

/* ---------- macros */

#define CHAR_BITS 8
#define SHORT_BITS 16

#define SIZEOF_BITS(value) (CHAR_BITS * sizeof(value))
#define stricmp csstricmp
#ifdef DEBUG
#define memcmp csmemcmp
#define memcpy csmemcpy
#define memmove csmemmove
#define memset csmemset
#define strcmp(s1, s2) strcmp_debug(s1, s2)
#define strlen strlen_debug
#define strncmp strncmp_debug
#define strncpy strncpy_debug
#else
#define csmemcmp memcmp
#define csmemcpy memcpy
#define csmemmove memmove
#define csmemset memset
#define strcmp_debug strcmp
#define strlen_debug strlen
#define strncat_debug strncat
#define strncmp_debug strncmp
#define strncpy_debug strncpy
#define strtok_debug strtok
#endif

/* Lets a loop count through an enum. */
#define ENUM_POSTFIX_INCREMENT(type) \
	type operator++(type &value, int) \
	{ \
		type old_value = value; \
		value = (type)(value + 1); \
		return old_value; \
	}
#define ENUM_PREFIX_INCREMENT(type) \
	type &operator++(type &value) \
	{ \
		value = (type)(value + 1); \
		return value; \
	}

#define MEG (1024 * 1024)

#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))

#define SQR(x) ((x) * (x))
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define FLOOR(n, floor) ((n) < (floor) ? (floor) : (n))
#define CEILING(n, ceiling) ((n) > (ceiling) ? (ceiling) : (n))
#define PIN(n, floor, ceiling) ((n) < (floor) ? (floor) : CEILING(n, ceiling))
#define CLAMP(n, floor, ceiling) PIN(n, floor, ceiling)
#define ABS(x) ((x >= 0) ? (x) : -(x))
#define SGN(x) ((x) != 0 ? ((x) < 0 ? -1 : 1) : 0)
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define IN_RANGE_INCLUSIVE(value, begin, end) ((value) >= (begin) && (value) <= (end))
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))

template<typename t_type>
inline bool _tmpl_IN_RANGE(t_type value, t_type begin, t_type end)
{
	return IN_RANGE(value, begin, end);
}

template<typename t_type>
inline t_type _tmpl_FLOOR(t_type value, t_type floor)
{
	return FLOOR(value, floor);
}

template<typename t_type>
inline t_type _tmpl_CEILING(t_type value, t_type ceiling)
{
	return CEILING(value, ceiling);
}

template<typename t_type>
inline t_type _tmpl_MIN(t_type a, t_type b)
{
	return MIN(a, b);
}

template<typename t_type>
inline t_type _tmpl_MAX(t_type a, t_type b)
{
	return MAX(a, b);
}

template<typename t_type>
inline t_type _tmpl_PIN(t_type value, t_type floor, t_type ceiling)
{
	return PIN(value, floor, ceiling);
}

#define FLAG(bit) (1 << (bit))
#define FLAG_64(bit) ((unsigned __int64)1 << (bit))
#define FLAG_RANGE(first_bit, last_bit) ((((FLAG((last_bit) - (first_bit)) - 1) << 1) | 1) << (first_bit))
#define TEST_FLAG(flags, bit) (((flags) & FLAG(bit)) != 0)
#define TEST_MASK(flags, mask) (((flags) & (mask)) != 0)
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define TEST_BIT_64(flags, bit) (((flags) & FLAG_64(bit)) != 0)
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define VALID_BITS(flags, count) (!((count) < SIZEOF_BITS(flags) && (count) > 0 && (((flags) >> ((count) ? (count) - 1 : 0)) >> 1) != 0))
#define SET_BIT(flags, bit, value) SET_FLAG(flags, bit, value)
#define SET_BIT_64(flags, bit, value) ((value) ? ((flags) |= FLAG_64(bit)) : ((flags) &= ~FLAG_64(bit)))
#define MASK(count) (FLAG(count) - 1)

#define BIT_VECTOR_SIZE_IN_LONGS(bit_count) ((((bit_count)+(LONG_BITS-1))>>LONG_BITS_BITS))
#ifdef TAG_BUILD
#define BIT_VECTOR_SIZE_IN_BYTES(bit_count) (BIT_VECTOR_SIZE_IN_LONGS(bit_count) * sizeof(unsigned long))
#endif
#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: (((unsigned long *)(vector))[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

#ifdef _XBOX
#define debug_break() __asm { int 3 }
#else
#define debug_break() __debugbreak()
#endif

#ifdef ASSERTS_ENABLED

#ifdef TAG_BUILD

#define halt(fatal) \
	do \
	{ \
		if (is_debugger_present()) \
		{ \
			debug_break(); \
		} \
		else if (g_catch_exceptions) \
		{ \
			do {} while (0); \
		} \
		else if (fatal) \
		{ \
			system_exit(NONE); \
		} \
	} while (0)

#else

#define halt(fatal) \
	do \
	{ \
		if (is_debugger_present() || !g_catch_exceptions) \
		{ \
			debug_break(); \
		} \
		else if (fatal) \
		{ \
			system_exit(NONE); \
		} \
	} while (0)

#endif // TAG_BUILD

#define match_display_assert(file, line, expression, string, fatal) \
	do \
	{ \
		if (!(expression)) \
		{ \
			display_assert(string, file, line, fatal); \
			halt(fatal); \
		} \
	} while (0)

/* 2007: a pointer that is checked where it is used, match_assert_return(file, line, structure)->clusters. Both names are ours. */
template<typename t_type>
__forceinline t_type *_assert_return(t_type *pointer, char const *string, char const *file, long line)
{
	if (!pointer)
	{
		display_assert(string, file, line, true);
		halt(true);
	}

	return pointer;
}

#define match_assert_return(file, line, pointer) _assert_return( pointer, #pointer, file, line )

/* The original file and line are spelled out: they are part of the code being matched.
   The v variants take a message, usually csnzprintf(temporary, sizeof(temporary), "...", ...). */
#define match_assert(file, line, expression) match_display_assert(file, line, expression, #expression, true)
#define match_vassert(file, line, expression, string) match_display_assert(file, line, expression, string, true)
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")
#define match_halt(file, line) match_vassert(file, line, false, "halt()")
#define match_malloc_assert(file, line, pointer) match_vassert(file, line, pointer, false ? NULL : #pointer)
#define match_warn(file, line, expression) match_display_assert(file, line, expression, #expression, false)
#define match_vwarn(file, line, expression, string) match_display_assert(file, line, expression, string, false)

// sapien's own files were compiled with /ZI: there __LINE__ is not a number but a variable of the function plus the distance from its first line
#ifdef SAPIEN_BUILD
#define match_line_base(line) static long __LINE__Var = line
#else
#define match_line_base(line) enum { __LINE__Var = line }
#endif

// the same in an inline function of a header, which other files include as well: only sapien's own begin with stdafx.h
#if defined(SAPIEN_BUILD) && defined(__STDAFX_H__)
#define match_header_line_base(line) static long __LINE__Var = line
#else
#define match_header_line_base(line) enum { __LINE__Var = line }
#endif

#else

#define match_display_assert(file, line, expression, string, fatal) do {} while (0)
#define match_assert(file, line, expression) do {} while (0)
#define match_vassert(file, line, expression, string) do {} while (0)
#define match_assert_return(file, line, pointer) (pointer)
#define match_unreachable(file, line) __assume(0)
#define match_halt(file, line) do {} while (0)
#define match_malloc_assert(file, line, pointer) do {} while (0)
#define match_warn(file, line, expression) do {} while (0)
#define match_vwarn(file, line, expression, string) do {} while (0)

#endif

enum e_language
{
	_language_english = 0,
	_language_japanese,
	_language_german,
	_language_french,
	_language_spanish,
	_language_italian,
	_language_korean,
	_language_traditional_chinese,
	_language_portuguese,
	k_language_count,
	k_first_language = _language_english,
	_language_invalid = NONE
};

enum e_region
{
	_region_north_america = 0,
	_region_japan,
	_region_rest_of_world,
	_region_manufacturing,
	k_region_count,
	_region_invalid = NONE
};

#define BYTE_MAX 255

/* ---------- forward declarations */

struct csstrtok_data
{
	char *next_string;
};

struct csstrtok_wide_data
{
	wchar_t *next_string;
};

struct csstrtok_native_wide_data
{
	__wchar_t *next_string;
};

#ifndef TAG_BUILD
/* What the tools have for wide characters, the game has twice for narrow ones; as nothing calls the second functions, all that is known of their character is its sign. */
typedef signed char csstr_character;
#endif

/* ---------- prototypes */

void cseries_initialize(void);
void cseries_dispose(void);
int csstricmp(char const *s1, char const *s2);
int csstricmp(__wchar_t const *s1, __wchar_t const *s2);
int csstricmp(wchar_t const *s1, wchar_t const *s2);
int csstrnicmp(char const *s1, char const *s2, unsigned int count);
char *csstristr(char const *haystack, char const *needle);
char *csstrnupr(char *s, unsigned int size);
#ifdef TAG_BUILD
wchar_t *csstrnupr(wchar_t *s, unsigned int size);
#else
csstr_character *csstrnupr(csstr_character *s, unsigned int size);
#endif
char *csstrnlwr(char *s, unsigned int size);
char *csstrtok(char *s, char const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data);
#ifdef TAG_BUILD
__wchar_t *csstrtok(__wchar_t *s, __wchar_t const *delimiters, bool skip_multiple_delimiters, csstrtok_native_wide_data *data);
#else
csstr_character *csstrtok(csstr_character *s, csstr_character const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data);
#endif
wchar_t *csstrtok(wchar_t *s, wchar_t const *delimiters, bool skip_multiple_delimiters, csstrtok_wide_data *data);
char *csnzappendf(char *buffer, unsigned int size, char const *format, ...);
wchar_t *csnzappendf(wchar_t *buffer, unsigned int size, wchar_t const *format, ...);
char *csnzappendf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, ...);
unsigned long string_to_tag(char const *s);
unsigned long string_hash(char const *s);
e_language get_current_language(void);
char const *get_language_suffix(e_language language);
char const *get_current_language_suffix(void);
wchar_t const *get_language_display_name(e_language language);
void get_localized_data_directory_name(e_language language, char *buffer, long count);
e_region get_current_region(void);
unsigned long get_xbox_region_from_e_region(e_region region);
e_region get_e_region_from_xbox_region(unsigned long xbox_region);
#if defined(DEBUG) && defined(_XBOX)
void stack_check_initialize(void);
void stack_check_trigger(byte *caller, long bytes_exceeded, long bytes_requested);
byte *check_stack(byte *caller, byte *stack_pointer, unsigned long size);
#else
#define stack_check_initialize()
#endif
#ifdef DEBUG
void display_assert(char const *information, char const *file, long line, bool fatal);
bool is_debugger_present(void);
#else
#define is_debugger_present() false
#endif
void system_exit(int code);

void memory_set_protection(void *address, long size, e_memory_protection protection);
char *tag_to_string(unsigned long t, char *s);
char *csstrnzcpy(char *s1, char const *s2, unsigned int size);
char *csstrnzcpy(char *s1, unsigned int size, char const *s2, unsigned int count);
wchar_t *csstrnzcpy(wchar_t *s1, wchar_t const *s2, unsigned int size);
wchar_t *csstrnzcpy(wchar_t *s1, unsigned int size, wchar_t const *s2, unsigned int count);
char *csstrnzcat(char *s1, char const *s2, unsigned int size);
wchar_t *csstrnzcat(wchar_t *s1, wchar_t const *s2, unsigned int size);
unsigned int csstrnlen(char const *s, unsigned int size);
unsigned int csstrnlen(wchar_t const *s, unsigned int size);
int __cdecl cvsnzprintf(char *buffer, unsigned int size, char const *format, char *arglist);
int __cdecl cvsnzprintf(wchar_t *buffer, unsigned int size, wchar_t const *format, char *arglist);
int __cdecl cvsnzprintf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, char *arglist);
int __cdecl cvsnzprintf(wchar_t *buffer, unsigned int buffer_size, unsigned int size, wchar_t const *format, char *arglist);
char *csnzprintf(char *buffer, unsigned int size, char const *format, ...);
wchar_t *csnzprintf(wchar_t *buffer, unsigned int size, wchar_t const *format, ...);
char *csnzprintf(char *buffer, unsigned int buffer_size, unsigned int size, char const *format, ...);
wchar_t *csnzprintf(wchar_t *buffer, unsigned int buffer_size, unsigned int size, wchar_t const *format, ...);

#ifdef DEBUG
extern "C"
{
	void *csmemcpy(void *destination, void const *source, unsigned int size);
	void *csmemmove(void *destination, void const *source, unsigned int size);
	void *csmemset(void *buffer, int c, unsigned int size);
	int csmemcmp(void const *a, void const *b, unsigned int size);
	unsigned int strlen_debug(char const *s);
	int strncmp_debug(char const *s1, char const *s2, unsigned int size);
	char *strncat_debug(char *s1, char const *s2, unsigned int size);
	char *strtok_debug(char *s, char const *delimiters);
	int strcmp_debug(char const *s1, char const *s2);
	char *strncpy_debug(char *s1, char const *s2, unsigned int size);
}
#endif

inline unsigned int align_address(unsigned int address, long alignment_bits);
inline void *align_pointer(void *pointer, long alignment_bits);
inline unsigned int address_from_pointer(void const *pointer);
inline void *pointer_from_address(unsigned int address);
inline void *offset_pointer(void *pointer, long offset);
inline void const *offset_pointer(void const *pointer, long offset);
inline long pointer_difference(void const *a, void const *b);
inline unsigned long align_up(unsigned long value, long alignment_bits);
inline bool address_is_aligned(unsigned int address, long alignment_bits);
inline bool pointer_is_aligned(void *pointer, long alignment_bits);

#ifdef DEBUG
void memmove_guarded(void *destination, void const *source, unsigned int size, void *bounds_start, unsigned int bounds_size);
#else
inline void memmove_guarded(void *destination, void const *source, unsigned int size, void *bounds_start, unsigned int bounds_size)
{
	memmove(destination, source, size);
}
#endif

/* ---------- globals */

extern char temporary[256];
extern bool g_catch_exceptions;
extern char const g_zero_buffer[256];
extern bool g_halt_on_stack_overflow;

/* ---------- inline code */

inline unsigned int align_address(unsigned int address, long alignment_bits)
{
	unsigned int mask = (1 << alignment_bits) - 1;

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return pointer_from_address(align_address(address_from_pointer(pointer), alignment_bits));
}

inline unsigned int address_from_pointer(void const *pointer)
{
	return (unsigned int)pointer;
}

inline void *pointer_from_address(unsigned int address)
{
	return (void *)address;
}

inline void *offset_pointer(void *pointer, long offset)
{
	return pointer_from_address(address_from_pointer(pointer) + offset);
}

inline void const *offset_pointer(void const *pointer, long offset)
{
	return pointer_from_address(address_from_pointer(pointer) + offset);
}

inline long pointer_difference(void const *a, void const *b)
{
	return (char const *)b - (char const *)a;
}

inline unsigned long align_up(unsigned long value, long alignment_bits)
{
	return (value + FLAG(alignment_bits) - 1) & (NONE << alignment_bits);
}

inline bool address_is_aligned(unsigned int address, long alignment_bits)
{
	return (address & MASK(alignment_bits)) == 0;
}

inline bool pointer_is_aligned(void *pointer, long alignment_bits)
{
	return address_is_aligned(address_from_pointer(pointer), alignment_bits);
}

#endif // __CSERIES_H__
