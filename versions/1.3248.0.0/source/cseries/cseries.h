#pragma once

#define NULL 0
#define CHAR_BITS 8
#define SIZEOF_BITS(value) (CHAR_BITS * sizeof(value))
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
#define FLAG(bit) (1 << (bit))
#define MASK(count) (FLAG(count) - 1)

typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;

typedef char *va_list;
extern "C" void __cdecl __va_start(va_list *, ...);
#define va_start(ap, x) ((void)__va_start(&ap, x))
#define va_end(ap) ((void)(ap = NULL))

extern "C" void *memcpy(void *destination, void const *source, size_t size);
extern "C" void *memmove(void *destination, void const *source, size_t size);
extern "C" int strcmp(char const *, char const *);
extern "C" size_t strlen_debug(char const *);
extern "C" int strcmp_debug(char const *, char const *);
extern "C" __declspec(dllimport) size_t strspn(char const *, char const *);

#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

extern "C" void *memset(void *destination, int value, unsigned __int64 size);
#define csmemset memset
#define csmemcpy memcpy

#define NONE (-1)
#define LONG_BITS 32
#define LONG_BITS_BITS 5
#define BIT_VECTOR_SIZE_IN_LONGS(bit_count) (((bit_count) + (LONG_BITS - 1)) >> LONG_BITS_BITS)

void display_assert(char const *information, char const *file, long line, bool fatal);
bool is_debugger_present(void);
extern bool g_catch_exceptions;
void system_exit(int code);

#define match_assert_action_impl(fatal) \
	if (is_debugger_present() || !g_catch_exceptions) \
	{ \
		__debugbreak(); \
	} \
	else if (fatal) \
	{ \
		system_exit(NONE); \
	}

// The unoptimized code in evaluate_color retains a second loop around this action.
// The extra scope also affects MSVC inlining in optimized functions.
#ifdef CSERIES_ASSERT_ACTION_LOOP
#define match_assert_action(fatal) do { match_assert_action_impl(fatal) } while (0);
#else
#define match_assert_action(fatal) match_assert_action_impl(fatal)
#endif

#define match_display_assert(file, line, expression, string, fatal) \
	do \
	{ \
		if (!(expression)) \
		{ \
			display_assert(string, file, line, fatal); \
			match_assert_action(fatal) \
		} \
	} while (0)

#define match_assert(file, line, expression) match_display_assert(file, line, expression, #expression, true)

extern char temporary[256];
char *csnzprintf(char *buffer, unsigned __int64 size, char const *format, ...);
char *csnzprintf(char *buffer, unsigned __int64 size, unsigned __int64 count, char const *format, ...);

char *csstrnzcpy(char *destination, char const *source, size_t size);
size_t csstrnlen(char const *s, size_t size);
int csstricmp(char const *, char const *);
int ascii_stricmp(char const *, char const *);
int ascii_strnicmp(char const *, char const *, size_t);
int cvsnzprintf(char *buffer, size_t size, char const *format, va_list arguments);
int cvsnzprintf(char *buffer, size_t buffer_size, size_t size, char const *format, va_list arguments);

#define match_vassert(file, line, expression, string) match_display_assert(file, line, expression, string, true)
#define match_vwarn(file, line, expression, string) match_display_assert(file, line, expression, string, false)
