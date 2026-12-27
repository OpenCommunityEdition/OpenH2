#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\cseries.cpp"

#undef csmemset
#undef csmemcpy

#define _TRUNCATE ((size_t)-1)
#define SWAP4 _byteswap_ulong
typedef signed char csstr_character;

struct csstrtok_data
{
	char *next_string;
};

struct csstrtok_wide_data
{
	wchar_t *next_string;
};

enum
{
	MAXIMUM_MEMCPY_SIZE = 0x20000000,
	MAXIMUM_MEMMOVE_SIZE = 0x20000000,
	MAXIMUM_MEMSET_SIZE = 0x20000000,
	MAXIMUM_MEMCMP_SIZE = 0x20000000,
	MAXIMUM_STRING_SIZE = 0x80000
};

extern "C"
{
	unsigned long __cdecl _byteswap_ulong(unsigned long);
	int memcmp(void const *, void const *, size_t);
	size_t strlen(char const *);
	size_t wcslen(wchar_t const *);
	__declspec(dllimport) int strncmp(char const *, char const *, size_t);
	__declspec(dllimport) int strncpy_s(char *, size_t, char const *, size_t);
	__declspec(dllimport) int strncat_s(char *, size_t, char const *, size_t);
	__declspec(dllimport) int wcsncpy_s(wchar_t *, size_t, wchar_t const *, size_t);
	__declspec(dllimport) int wcsncat_s(wchar_t *, size_t, wchar_t const *, size_t);
	__declspec(dllimport) unsigned short towlower(unsigned short);
	__declspec(dllimport) int toupper(int);
	__declspec(dllimport) int tolower(int);
	__declspec(dllimport) size_t wcsspn(wchar_t const *, wchar_t const *);
	__declspec(dllimport) char *strpbrk(char *, char const *);
	__declspec(dllimport) wchar_t *wcspbrk(wchar_t *, wchar_t const *);
	int strncmp_debug(char const *, char const *, size_t);
	char *strncpy_debug(char *, char const *, size_t);
	void *csmemcpy(void *, void const *, size_t);
	void *csmemset(void *, int, size_t);
	void *csmemmove(void *, void const *, size_t);
	int csmemcmp(void const *, void const *, size_t);
	__declspec(dllimport) int __stdio_common_vsnprintf_s(unsigned __int64, char *, size_t, size_t, char const *, void *, va_list);
	__declspec(dllimport) int __stdio_common_vsnwprintf_s(unsigned __int64, wchar_t *, size_t, size_t, wchar_t const *, void *, va_list);
	unsigned __int64 *__local_stdio_printf_options(void);
}

void debug_memory_manager_initialize(void);
void threads_initialize(void);
void profile_initialize(void);
void debug_memory_free_for_exit(void);
void threads_dispose(void);
void stack_walk(short levels_to_ignore);
void editor_save_progress(void);
char const *shell_get_version(void);
void call_fatal_error_callbacks(void);
void handle_fatal_error(unsigned long code, char const *information);
int cvsnzprintf(wchar_t *buffer, size_t size, wchar_t const *format, char *arglist);
int cvsnzprintf(wchar_t *buffer, size_t buffer_size, size_t size, wchar_t const *format, char *arglist);

void cseries_initialize(void)
{
	debug_memory_manager_initialize();
	threads_initialize();
	profile_initialize();
}

void cseries_dispose(void)
{
	debug_memory_free_for_exit();
	threads_dispose();
}

void display_assert(char const *information, char const *file, long line, bool fatal)
{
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
		handle_fatal_error(NONE, information);
	}
}

void *csmemcpy(void *destination, void const *source, size_t size)
{
	match_assert(THIS_FILE, 408, size==0 || (destination && source));
	match_assert(THIS_FILE, 409, size>=0 && size<MAXIMUM_MEMCPY_SIZE);
	match_assert(THIS_FILE, 410, (byte *)source+size<=(byte *)destination || (byte *)destination+size<=(byte *)source);

	return memcpy(destination, source, size);
}

void *csmemmove(void *destination, void const *source, size_t size)
{
	match_assert(THIS_FILE, 421, size==0 || (destination && source));
	match_assert(THIS_FILE, 422, size>=0 && size<=MAXIMUM_MEMMOVE_SIZE);

	return memmove(destination, source, size);
}

void *csmemset(void *destination, int c, size_t size)
{
	match_assert(THIS_FILE, 474, size==0 || destination);
	match_assert(THIS_FILE, 475, size>=0 && size<=MAXIMUM_MEMSET_SIZE);

	return memset(destination, c, size);
}

int csmemcmp(void const *p1, void const *p2, size_t size)
{
	match_assert(THIS_FILE, 486, size==0 || (p1 && p2));
	match_assert(THIS_FILE, 487, size>=0 && size<=MAXIMUM_MEMCMP_SIZE);

	return memcmp(p1, p2, size);
}

bool ascii_isupper(int c)
{
	return c >= 'A' && c <= 'Z';
}

bool ascii_islower(int c)
{
	return c >= 'a' && c <= 'z';
}

bool ascii_isdigit(int c)
{
	return c >= '0' && c <= '9';
}

bool ascii_isalnum(int c)
{
	return ascii_isupper(c) || ascii_islower(c) || ascii_isdigit(c);
}

bool ascii_isspace(char c)
{
	return (c >= '\t' && c <= '\r') || c == ' ';
}

bool ascii_isspace(int c)
{
	return (c >= '\t' && c <= '\r') || c == ' ';
}

int ascii_tolower(int c)
{
	return ascii_isupper(c) ? c + 'a' - 'A' : c;
}

int ascii_toupper(int c)
{
	return ascii_islower(c) ? c + 'A' - 'a' : c;
}

template<typename t_character>
int csstricmp_template(t_character const *s1, t_character const *s2)
{
	int i;

	match_assert(THIS_FILE, 760, s1 && s2);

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

int csstricmp(char const *s1, char const *s2)
{
	return csstricmp_template(s1, s2);
}

int csstricmp(csstr_character const *s1, csstr_character const *s2)
{
	return csstricmp_template((char const *)s1, (char const *)s2);
}

int csstricmp(wchar_t const *s1, wchar_t const *s2)
{
	return csstricmp_template(s1, s2);
}

int csstrnicmp(char const *s1, char const *s2, size_t count)
{
	unsigned int i;

	match_assert(THIS_FILE, 799, s1 && s2);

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
	char sc;
	char c;
	size_t len;

	if ((c = *needle++) != '\0')
	{
		len = strlen_debug(needle);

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

char *csstrnzcpy(char *s1, char const *s2, size_t size)
{
	match_assert(THIS_FILE, 863, s1 && s2);
	match_assert(THIS_FILE, 864, size>0 && size<MAXIMUM_STRING_SIZE);

	strncpy_s(s1, size, s2, _TRUNCATE);

	return s1;
}

char *csstrnzcpy(char *s1, size_t size, char const *s2, size_t count)
{
	match_assert(THIS_FILE, 880, s1 && s2);
	match_assert(THIS_FILE, 881, size>0 && size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 882, count>0 && count<MAXIMUM_STRING_SIZE);

	strncpy_s(s1, size, s2, count);

	return s1;
}

wchar_t *csstrnzcpy(wchar_t *s1, wchar_t const *s2, size_t size)
{
	match_assert(THIS_FILE, 893, s1 && s2);
	match_assert(THIS_FILE, 894, size>0 && size<MAXIMUM_STRING_SIZE);

	wcsncpy_s(s1, size, s2, _TRUNCATE);

	return s1;
}

wchar_t *csstrnzcpy(wchar_t *s1, size_t size, wchar_t const *s2, size_t count)
{
	match_assert(THIS_FILE, 910, s1 && s2);
	match_assert(THIS_FILE, 911, size>0 && size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 912, count>0 && count<MAXIMUM_STRING_SIZE);

	wcsncpy_s(s1, size, s2, count);

	return s1;
}

char *csstrnzcat(char *s1, char const *s2, size_t size)
{
	match_assert(THIS_FILE, 928, s1 && s2);
	match_assert(THIS_FILE, 929, size>0 && size<MAXIMUM_STRING_SIZE);

	strncat_s(s1, size, s2, _TRUNCATE);

	return s1;
}

wchar_t *csstrnzcat(wchar_t *s1, wchar_t const *s2, size_t size)
{
	match_assert(THIS_FILE, 944, s1 && s2);
	match_assert(THIS_FILE, 945, size>0 && size<MAXIMUM_STRING_SIZE);

	wcsncat_s(s1, size, s2, _TRUNCATE);

	return s1;
}

template<typename t_character>
size_t csstrnlen_template(t_character const *s, size_t size)
{
	long length = 0;

	match_assert(THIS_FILE, 959, s);
	match_assert(THIS_FILE, 960, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (length < size && *s++)
	{
		length++;
	}

	return length;
}

size_t csstrnlen(char const *s, size_t size)
{
	return csstrnlen_template(s, size);
}

size_t csstrnlen(wchar_t const *s, size_t size)
{
	return csstrnlen_template(s, size);
}

char *csstrnupr(char *s, size_t size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 975, s);
	match_assert(THIS_FILE, 976, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = toupper(*ptr);
		ptr++;
	}

	return s;
}

csstr_character *csstrnupr(csstr_character *s, size_t size)
{
	csstr_character *ptr = s;

	match_assert(THIS_FILE, 989, s);
	match_assert(THIS_FILE, 990, size>=0 && size<MAXIMUM_STRING_SIZE);

	while (*ptr != '\0' && size-- > 0)
	{
		*ptr = toupper(*ptr);
		ptr++;
	}

	return s;
}

char *csstrnlwr(char *s, size_t size)
{
	char *ptr = s;

	match_assert(THIS_FILE, 1003, s);
	match_assert(THIS_FILE, 1004, size>=0 && size<MAXIMUM_STRING_SIZE);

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
	match_assert(THIS_FILE, 1035, data);
	match_assert(THIS_FILE, 1036, delimiters);

	char *next_string = s == NULL ? data->next_string : s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += strspn(next_string, delimiters);
		match_assert(THIS_FILE, 1044, next_string);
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

csstr_character *csstrtok(csstr_character *s, csstr_character const *delimiters, bool skip_multiple_delimiters, csstrtok_data *data)
{
	match_assert(THIS_FILE, 1080, data);
	match_assert(THIS_FILE, 1081, delimiters);

	char *next_string = s == NULL ? data->next_string : (char *)s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += strspn(next_string, (char const *)delimiters);
		match_assert(THIS_FILE, 1089, next_string);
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

wchar_t *csstrtok(wchar_t *s, wchar_t const *delimiters, bool skip_multiple_delimiters, csstrtok_wide_data *data)
{
	match_assert(THIS_FILE, 1125, data);
	match_assert(THIS_FILE, 1126, delimiters);

	wchar_t *next_string = s == NULL ? data->next_string : s;

	if (skip_multiple_delimiters && next_string)
	{
		next_string += wcsspn(next_string, delimiters);
		match_assert(THIS_FILE, 1134, next_string);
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

char *csnzprintf(char *buffer, size_t size, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, size, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzprintf(wchar_t *buffer, size_t size, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, size, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzprintf(char *buffer, size_t buffer_size, size_t size, char const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, buffer_size, size, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzprintf(wchar_t *buffer, size_t buffer_size, size_t size, wchar_t const *format, ...)
{
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, buffer_size, size, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzappendf(char *buffer, size_t size, char const *format, ...)
{
	va_list arglist;
	long current_length = strlen_debug(buffer);

	match_assert(THIS_FILE, 1237, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

wchar_t *csnzappendf(wchar_t *buffer, size_t size, wchar_t const *format, ...)
{
	va_list arglist;
	long current_length = wcslen(buffer);

	match_assert(THIS_FILE, 1256, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

char *csnzappendf(char *buffer, size_t buffer_size, size_t size, char const *format, ...)
{
	va_list arglist;
	long current_length = strlen_debug(buffer);

	match_assert(THIS_FILE, 1278, current_length>=0 && current_length<size);

	va_start(arglist, format);
	cvsnzprintf(buffer + current_length, buffer_size - current_length, size == _TRUNCATE ? _TRUNCATE : size - current_length, format, arglist);
	va_end(arglist);

	return buffer;
}

inline int _vsnprintf_s(char *buffer, size_t capacity, size_t count, char const *format, va_list args)
{
	int result = __stdio_common_vsnprintf_s(*__local_stdio_printf_options(), buffer, capacity, count, format, NULL, args);
	return result < 0 ? -1 : result;
}

inline int _vsnwprintf_s(wchar_t *buffer, size_t capacity, size_t count, wchar_t const *format, va_list args)
{
	int result = __stdio_common_vsnwprintf_s(*__local_stdio_printf_options(), buffer, capacity, count, format, NULL, args);
	return result < 0 ? -1 : result;
}

int __cdecl cvsnzprintf(char *buffer, size_t size, char const *format, char *arglist)
{
	match_assert(THIS_FILE, 1296, buffer);
	match_assert(THIS_FILE, 1297, format);
	match_assert(THIS_FILE, 1298, size > 0);

	int chars_written = _vsnprintf_s(buffer, size, _TRUNCATE, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(wchar_t *buffer, size_t size, wchar_t const *format, char *arglist)
{
	match_assert(THIS_FILE, 1314, buffer);
	match_assert(THIS_FILE, 1315, format);
	match_assert(THIS_FILE, 1316, size > 0);

	int chars_written = _vsnwprintf_s(buffer, size, _TRUNCATE, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(char *buffer, size_t buffer_size, size_t size, char const *format, char *arglist)
{
	match_assert(THIS_FILE, 1353, buffer);
	match_assert(THIS_FILE, 1354, format);
	match_assert(THIS_FILE, 1355, size > 0);

	int chars_written = _vsnprintf_s(buffer, buffer_size, size, format, arglist);

	return chars_written;
}

int __cdecl cvsnzprintf(wchar_t *buffer, size_t buffer_size, size_t size, wchar_t const *format, char *arglist)
{
	match_assert(THIS_FILE, 1373, buffer);
	match_assert(THIS_FILE, 1374, format);
	match_assert(THIS_FILE, 1375, size > 0);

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
	crc_checksum_buffer(&hash, s, (long)strlen_debug(s));

	return hash;
}

int strcmp_debug(char const *s1, char const *s2)
{
	match_assert(THIS_FILE, 1493, s1 && s2);

	return strcmp(s1, s2);
}

int strncmp_debug(char const *s1, char const *s2, size_t size)
{
	match_assert(THIS_FILE, 1518, s1 && s2);
	match_assert(THIS_FILE, 1519, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncmp(s1, s2, size);
}

char *strncpy_debug(char *s1, char const *s2, size_t size)
{
	match_assert(THIS_FILE, 1532, s1 && s2);
	match_assert(THIS_FILE, 1533, size>=0 && size<MAXIMUM_STRING_SIZE);

	strncpy_s(s1, size, s2, size);

	return s1;
}

size_t strlen_debug(char const *s)
{
	match_assert(THIS_FILE, 1546, s);

	size_t length = strlen(s);
	match_assert(THIS_FILE, 1548, length>=0 && length<MAXIMUM_STRING_SIZE);

	return length;
}

enum
{
	cache_pointers_max_count = 32768,
	k_physical_memory_page_mask = 4095
};

enum e_memory_protection
{
	_memory_protection_noaccess = 0,
	_memory_protection_readonly,
	_memory_protection_readwrite
};

void *cache_pointers[cache_pointers_max_count];
long cache_pointers_count = 1;

void cache_pointers_clear(void)
{
	memset(cache_pointers, 0, sizeof(cache_pointers));
	cache_pointers_count = 1;
}

void *cache_pointers_get(long handle)
{
	match_assert(THIS_FILE, 248, handle >= 0 && handle < cache_pointers_count);

	return cache_pointers[handle];
}

long cache_pointers_store(void *pointer)
{
	match_assert(THIS_FILE, 258, cache_pointers_count < cache_pointers_max_count);

	long handle = cache_pointers_count;
	cache_pointers_count++;
	cache_pointers[handle] = pointer;
	return handle;
}

void memmove_guarded(void *destination, void const *source, size_t size, void *bounds_start, size_t bounds_size)
{
	if (size)
	{
		memmove(destination, source, size);
	}
}

void memory_set_protection(void *address, long size, e_memory_protection protection)
{
	match_assert(THIS_FILE, 1592, size >= 0);

	if (size > 0)
	{
		match_assert(THIS_FILE, 1599, (((size_t) address) & k_physical_memory_page_mask) == 0);
		match_assert(THIS_FILE, 1600, (size & k_physical_memory_page_mask) == 0);
	}
}

// The names of these ASCII case conversion and comparison routines are inferred.
char *ascii_strnupr(char *string, size_t count)
{
	match_assert(THIS_FILE, 599, string!=NULL || count==0);
	match_assert(THIS_FILE, 600, count>=0 && count<MAXIMUM_STRING_SIZE);

	for (long i = 0; i < count && string[i]; i++)
	{
		if (ascii_islower(string[i]))
		{
			string[i] += 'A' - 'a';
		}
	}

	return string;
}

char *ascii_strnlwr(char *string, size_t count)
{
	match_assert(THIS_FILE, 617, string!=NULL || count==0);
	match_assert(THIS_FILE, 618, count>=0 && count<MAXIMUM_STRING_SIZE);

	for (size_t i = 0; i < count && string[i]; i++)
	{
		if (ascii_isupper(string[i]))
		{
			string[i] += 'a' - 'A';
		}
	}

	return string;
}

int ascii_stricmp(char const *s1, char const *s2)
{
	match_assert(THIS_FILE, 721, s1 && s2);

	for (size_t i = 0; ; i++)
	{
		int a = ascii_tolower(s1[i]);
		int b = ascii_tolower(s2[i]);

		if (a == 0)
		{
			return b != 0 ? -1 : 0;
		}
		else if (b == 0)
		{
			return a != 0 ? 1 : 0;
		}
		else if (a != b)
		{
			return a > b ? 1 : -1;
		}
	}
}

int ascii_strnicmp(char const *s1, char const *s2, size_t count)
{
	match_assert(THIS_FILE, 676, s1 && s2);

	for (size_t i = 0; i != count; i++)
	{
		int a = ascii_tolower(s1[i]);
		int b = ascii_tolower(s2[i]);

		if (a == 0)
		{
			return b != 0 ? -1 : 0;
		}
		else if (b == 0)
		{
			return a != 0 ? 1 : 0;
		}
		else if (a != b)
		{
			return a > b ? 1 : -1;
		}
	}

	return 0;
}

long ascii_strstr(char const *look_inside, char const *look_for)
{
	match_assert(THIS_FILE, 637, look_for && look_inside);

	long result = NONE;
	long length = (long)strlen_debug(look_for);
	if (!length)
	{
		result = 0;
	}
	else
	{
		int first = ascii_tolower(look_for[0]);
		for (long i = 0; ; i++)
		{
			int c = ascii_tolower(look_inside[i]);
			if (!c)
			{
				break;
			}
			if (first == c && !ascii_strnicmp(look_inside + i, look_for, length))
			{
				result = i;
				break;
			}
		}
	}

	return result;
}

extern "C" __declspec(dllimport) unsigned long LocaleNameToLCID(wchar_t const *, unsigned long);
extern "C" __declspec(dllimport) wchar_t *wcsncpy(wchar_t *, wchar_t const *, size_t);

// Locale names and the distinction between voice and text are inferred from the language masks.
enum e_language : int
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
	_language_spanish_spain,
	_language_portuguese_brazil,
	_language_simplified_chinese,
	k_language_count
};

enum
{
	LOCALE_NAME_MAX_LENGTH = 85,
	LANG_CHINESE = 4,
	LANG_GERMAN = 7,
	LANG_SPANISH = 10,
	LANG_FRENCH = 12,
	LANG_ITALIAN = 16,
	LANG_JAPANESE = 17,
	LANG_KOREAN = 18,
	LANG_PORTUGUESE = 22,
	SUBLANG_SPANISH = 1,
	SUBLANG_SPANISH_MEXICAN = 2,
	SUBLANG_SPANISH_MODERN = 3,
	SUBLANG_CHINESE_TRADITIONAL = 1,
	SUBLANG_CHINESE_SIMPLIFIED = 2,
	SUBLANG_CHINESE_HONGKONG = 3,
	SUBLANG_CHINESE_SINGAPORE = 4,
	SUBLANG_PORTUGUESE_BRAZILIAN = 1
};

wchar_t g_voice_locale[LOCALE_NAME_MAX_LENGTH];
wchar_t g_text_locale[LOCALE_NAME_MAX_LENGTH];
bool g_current_language_valid;
bool g_text_language_valid;
e_language g_current_language = (e_language)NONE;
e_language g_text_language = (e_language)NONE;
e_language g_language_override = (e_language)NONE;

wchar_t const *system_get_voice_locale(void)
{
	return g_voice_locale;
}

wchar_t const *system_get_text_locale(void)
{
	return g_text_locale;
}

void system_set_locales(wchar_t const *voice, wchar_t const *text)
{
	wcsncpy(g_voice_locale, voice, LOCALE_NAME_MAX_LENGTH);
	wcsncpy(g_text_locale, text, LOCALE_NAME_MAX_LENGTH);
	g_text_language_valid = false;
	g_current_language_valid = false;
}

e_language get_current_language(void)
{
	if (g_current_language_valid)
	{
		return g_current_language;
	}

	if (wcslen(g_voice_locale) < 1)
	{
		g_current_language = _language_english;
	}
	else
	{
		unsigned long locale = LocaleNameToLCID(g_voice_locale, 0);
		unsigned short language = (unsigned short)locale & 0x3ff;
		unsigned short sublanguage = (unsigned short)locale >> 10;

		g_current_language = _language_english;
		if (language == LANG_SPANISH)
		{
			if (sublanguage == SUBLANG_SPANISH_MEXICAN)
			{
				g_current_language = _language_spanish;
			}
		}
		else if (language == LANG_FRENCH)
		{
			g_current_language = _language_french;
		}
		else if (language == LANG_ITALIAN)
		{
			g_current_language = _language_italian;
		}
		else if (language == LANG_GERMAN)
		{
			g_current_language = _language_german;
		}
		else if (language == LANG_KOREAN)
		{
			g_current_language = _language_korean;
		}
		else if (language == LANG_JAPANESE)
		{
			g_current_language = _language_japanese;
		}
		else if (language == LANG_CHINESE)
		{
			if (sublanguage == SUBLANG_CHINESE_SINGAPORE || sublanguage == SUBLANG_CHINESE_TRADITIONAL)
			{
				g_current_language = _language_traditional_chinese;
			}
		}
	}

	g_current_language_valid = true;
	return g_current_language;
}

e_language get_text_language(void)
{
	if (g_text_language_valid)
	{
		return g_text_language;
	}

	if (wcslen(g_text_locale) < 1)
	{
		g_text_language = _language_english;
	}
	else
	{
		unsigned long locale = LocaleNameToLCID(g_text_locale, 0);
		unsigned short language = (unsigned short)locale & 0x3ff;
		unsigned short sublanguage = (unsigned short)locale >> 10;

		g_text_language = _language_english;
		if (language == LANG_SPANISH)
		{
			if (sublanguage == SUBLANG_SPANISH_MEXICAN)
			{
				g_text_language = _language_spanish;
			}
			else if (sublanguage == SUBLANG_SPANISH || sublanguage == SUBLANG_SPANISH_MODERN)
			{
				g_text_language = _language_spanish_spain;
			}
		}
		else if (language == LANG_FRENCH)
		{
			g_text_language = _language_french;
		}
		else if (language == LANG_ITALIAN)
		{
			g_text_language = _language_italian;
		}
		else if (language == LANG_GERMAN)
		{
			g_text_language = _language_german;
		}
		else if (language == LANG_KOREAN)
		{
			g_text_language = _language_korean;
		}
		else if (language == LANG_JAPANESE)
		{
			g_text_language = _language_japanese;
		}
		else if (language == LANG_CHINESE)
		{
			if (sublanguage == SUBLANG_CHINESE_SINGAPORE ||
				sublanguage == SUBLANG_CHINESE_TRADITIONAL ||
				sublanguage == SUBLANG_CHINESE_HONGKONG)
			{
				g_text_language = _language_traditional_chinese;
			}
			else
			{
				g_text_language = _language_simplified_chinese;
			}
		}
		else if (language == LANG_PORTUGUESE)
		{
			g_text_language = sublanguage == SUBLANG_PORTUGUESE_BRAZILIAN ? _language_portuguese_brazil : _language_english;
		}
	}

	g_text_language_valid = true;
	return g_text_language;
}

e_language get_current_text_language(void)
{
	if (g_text_language_valid)
	{
		return g_text_language;
	}

	return get_text_language();
}

e_language get_active_language(void)
{
	if (g_language_override == NONE)
	{
		return get_current_language();
	}

	return g_language_override;
}

void set_language_override(e_language language)
{
	g_language_override = language;
}

char const *get_language_locale(void)
{
	static char const *language_locales[] =
	{
		"english-US",
		"japanese-Japan",
		"german-Gemany", // Spelling in the original table.
		"french-France",
		"spanish-Mexico",
		"italian-Italy",
		"korean-korea",
		"chinese-Hong Kong",
		"portuguese-Brazil"
	};

	return language_locales[get_current_language()];
}

char const *get_language_suffix(e_language language)
{
	static struct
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
		{ _language_portuguese, "pt" },
		{ _language_spanish_spain, "es" },
		{ _language_portuguese_brazil, "pt_br" },
		{ _language_simplified_chinese, "chs" }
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
	static struct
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
		{ _language_portuguese, L"portuguese" },
		{ _language_spanish_spain, L"es-es" },
		{ _language_portuguese_brazil, L"pt-br" },
		{ _language_simplified_chinese, L"chs" }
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

void *system_malloc_tracked(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
void system_free_tracked(void *pointer, char const *file, long line);
void *debug_malloc(size_t size, long alignment_bits, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *file, long line);

void *c_system_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return system_malloc_tracked(size, file, line, type, subtype, name);
}

void c_system_allocation::deallocate(void *pointer, char const *file, long line)
{

	system_free_tracked(pointer, file, line);
}

void *c_normal_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return debug_malloc(size, 0, file, line, type, subtype, name);
}

void c_normal_allocation::deallocate(void *pointer, char const *file, long line)
{
	debug_free(pointer, file, line);
}

void *c_no_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	match_vassert(THIS_FILE, 1734, false, "no allocation allocator called");

	return NULL;
}

void c_no_allocation::deallocate(void *pointer, char const *file, long line)
{
}

// The linker supplies the bounds of the read-only data section.
extern char const g_read_only_data_start[];
extern char const g_read_only_data_end[];

bool is_string_literal(char const *string)
{
	return string >= g_read_only_data_start && string <= g_read_only_data_end;
}

c_flags<e_language, word, k_language_count> g_voice_languages(0xFF);
c_flags<e_language, word, k_language_count> g_text_languages(0xEFF);
