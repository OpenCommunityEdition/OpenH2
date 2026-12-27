#ifndef __CSERIES_H__
#define __CSERIES_H__
#pragma once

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

#define SHORT_MAX 32767
#define SHORT_MIN (-32768)
#define UNSIGNED_LONG_MAX 0xFFFFFFFF

enum
{
	UNSIGNED_CHAR_MAX = 255,
	UNSIGNED_SHORT_MAX = 65535,
	LONG_BITS = 32,
	LONG_BITS_BITS = 5,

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
#define strcat strcat_debug
#define strcmp strcmp_debug
#define strcpy strcpy_debug
#define strlen strlen_debug
#define strncat strncat_debug
#define strncmp strncmp_debug
#define strncpy strncpy_debug
#define strtok strtok_debug
#else
#define csmemcmp memcmp
#define csmemcpy memcpy
#define csmemmove memmove
#define csmemset memset
#define strcat_debug strcat
#define strcmp_debug strcmp
#define strcpy_debug strcpy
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
#define EVEN(x) (((x) & 1) == 0)
#define ABS(x) ((x >= 0) ? (x) : -(x))
#define SGN(x) ((x) != 0 ? ((x) < 0 ? -1 : 1) : 0)
#define IN_RANGE(value, begin, end) (PIN(value, begin, end) == (value))
#define IN_RANGE_INCLUSIVE(value, begin, end) ((value) >= (begin) && (value) <= (end))
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))

#define FLAG(bit) (1 << (bit))
#define FLAG_RANGE(first_bit, last_bit) ((FLAG((last_bit) + 1 - (first_bit)) - 1) << (first_bit))
#define TEST_FLAG(flags, bit) (((flags) & FLAG(bit)) != 0)
#define TEST_FLAG_RANGE(flags, first_bit, last_bit) (((flags) & FLAG_RANGE(first_bit, last_bit)) != 0)
#define TEST_MASK(flags, mask) (((flags) & (mask)) != 0)
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define VALID_FLAGS(flags, count) VALID_BITS(flags, count)
#define VALID_BITS(flags, count) (!((count) < SIZEOF_BITS(flags) && ((flags) >> (count)) != 0))
#define SET_BIT(flags, bit, value) SET_FLAG(flags, bit, value)
#define MASK(count) (FLAG(count) - 1)

#define BIT_VECTOR_SIZE_IN_LONGS(bit_count) ((((bit_count)+(LONG_BITS-1))>>LONG_BITS_BITS))
#define BIT_VECTOR_SIZE_IN_BYTES(bit_count) (BIT_VECTOR_SIZE_IN_LONGS(bit_count) * sizeof(long))
#define BIT_VECTOR_TEST_FLAG(vector, bit) (((vector)[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? ((vector)[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: ((vector)[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

#ifdef ASSERTS_ENABLED

#define debug_break() \
	do \
	{ \
		if (is_debugger_present()) \
		{ \
			__asm { int 3 } \
		} \
	} while (0)

#define halt(fatal) \
	do \
	{ \
		if (is_debugger_present()) \
		{ \
			debug_break(); \
		} \
		else if (fatal) \
		{ \
			system_exit(NONE); \
		} \
	} while (0)

#define match_display_assert(file, line, expression, string, fatal) \
	do \
	{ \
		if (!(expression)) \
		{ \
			display_assert(string, file, line, fatal); \
			halt(fatal); \
		} \
	} while (0)

/* The v variants take a message, usually csprintf(temporary, "...", ...). */
#define match_assert(file, line, expression) match_display_assert(file, line, expression, #expression, true)
#define match_vassert(file, line, expression, string) match_display_assert(file, line, expression, string, true)
#define match_unreachable(file, line) match_vassert(file, line, false, "unreachable")
#define match_halt(file, line) match_vassert(file, line, false, NULL)
#define match_warn(file, line, expression) match_display_assert(file, line, expression, #expression, false)
#define match_vwarn(file, line, expression, string) match_display_assert(file, line, expression, string, false)

#else

#define debug_break() do {} while (0)
#define halt(fatal) do {} while (0)
#define match_display_assert(file, line, expression, string, fatal) do {} while (0)
#define match_assert(file, line, expression) do {} while (0)
#define match_vassert(file, line, expression, string) do { if (0) {} } while (0)
#define match_unreachable(file, line) __assume(0)
#define match_halt(file, line) do {} while (0)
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

/* ---------- forward declarations */

struct csstrtok_data
{
	char *next_string;
};

/* ---------- prototypes */

void cseries_initialize(void);
void cseries_dispose(void);
extern "C" char *__cdecl csstrupr(char *s);
extern "C" char *csstrlwr(char *s);
int csstricmp(char const *s1, char const *s2);
int csstrnicmp(char const *s1, char const *s2, unsigned int count);
char *csstristr(char const *haystack, char const *needle);
char *csstrnupr(char *s, unsigned int size);
char *csstrnlwr(char *s, unsigned int size);
extern "C" char *csstrlwr(char *s);
char *csstrtok(char *s, char const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data);
char *csnzappendf(char *buffer, unsigned int size, char const *format, ...);
unsigned long string_to_tag(char const *s);
unsigned long string_hash(char const *s);
#ifdef DEBUG
void display_assert(char const *information, char *file, long line, bool fatal);
bool is_debugger_present(void);
#else
#define is_debugger_present() false
#endif
void system_exit(int code);

void memory_set_protection(void *address, long size, e_memory_protection protection);
char *tag_to_string(unsigned long t, char *s);
char *csstrnzcpy(char *s1, char const *s2, unsigned int size);
char *csstrnzcat(char *s1, char const *s2, unsigned int size);
unsigned int csstrnlen(char const *s, unsigned int size);
char *csprintf(char *buffer, char const *format, ...);
char *csnzprintf(char *buffer, unsigned int size, char const *format, ...);

#ifdef DEBUG
extern "C"
{
	void *csmemcpy(void *destination, void const *source, unsigned int size);
	void *csmemmove(void *destination, void const *source, unsigned int size);
	void *csmemset(void *buffer, int c, unsigned int size);
	int csmemcmp(void const *a, void const *b, unsigned int size);
	unsigned int strlen_debug(char const *s);
	int strncmp_debug(char const *s1, char const *s2, unsigned int size);
	char *strcat_debug(char *s1, char const *s2);
	char *strcpy_debug(char *destination, char const *source);
	char *strncat_debug(char *s1, char const *s2, unsigned int size);
	char *strtok_debug(char *s, char const *delimiters);
	char *strcat_debug(char *s1, char const *s2);
	int strcmp_debug(char const *s1, char const *s2);
	char *strcpy_debug(char *s1, char const *s2);
	char *strncpy_debug(char *s1, char const *s2, unsigned int size);
	char *__cdecl csstrupr(char *string);
	char *csstrlwr(char *string);
}
#endif

inline unsigned int align_address(unsigned int address, long alignment_bits);
inline unsigned int address_from_pointer(void const *pointer);
inline void *pointer_from_address(unsigned int address);
inline void *align_pointer(void *pointer, long alignment_bits);
inline void *offset_pointer(void *pointer, long offset);
inline void const *offset_pointer(void const *pointer, long offset);
inline long pointer_difference(void const *a, void const *b);
inline bool address_is_aligned(unsigned int address, long alignment_bits);
inline bool pointer_is_aligned(void *pointer, long alignment_bits);

#ifdef DEBUG
#else
#endif

/* ---------- globals */

extern char temporary[256];

/* ---------- inline code */

inline unsigned int align_address(unsigned int address, long alignment_bits)
{
	unsigned int mask = (1 << alignment_bits) - 1;

	return (address + mask) & ~mask;
}

inline unsigned int address_from_pointer(void const *pointer)
{
	return (unsigned int)pointer;
}

inline void *pointer_from_address(unsigned int address)
{
	return (void *)address;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return pointer_from_address(align_address(address_from_pointer(pointer), alignment_bits));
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

inline bool address_is_aligned(unsigned int address, long alignment_bits)
{
	return (address & MASK(alignment_bits)) == 0;
}

inline bool pointer_is_aligned(void *pointer, long alignment_bits)
{
	return address_is_aligned(address_from_pointer(pointer), alignment_bits);
}

#endif // __CSERIES_H__
