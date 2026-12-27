/* ---------- headers */

/* The character tests are the functions of the library, not the inline ones of the header. */
#define _WCTYPE_INLINE_DEFINED

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "text/unicode.h"

#include <new>
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "..\\text\\unicode.cpp"

enum
{
	k_maximum_ascii_character = 0x7F,
	k_escape_character = '|'
};

/* Characters above 0xFFFF are two words in UTF-16, with ten bits each. */
enum
{
	k_first_supplementary_character = 0x10000,
	k_last_unicode_character = 0x10FFFF,
	k_first_high_surrogate = 0xD800,
	k_last_high_surrogate = 0xDBFF,
	k_first_low_surrogate = 0xDC00,
	k_last_low_surrogate = 0xDFFF,
	k_surrogate_bits = 10
};

/* ---------- macros */

/* A check that is compiled out; the statement it leaves is needed. */
#define check_destination_buffer(string) do {} while (0)

/* ---------- types */

struct s_escape_character
{
	wchar_t wchar_character;
	e_utf32 unicode_character;
};

/* ---------- prototypes */

static utf32 wchar_escape_character_to_utf32(wchar_t character, bool *out_found_escape_character);

template <typename t_character>
void string_to_utf32_string(t_character const *in_src, utf32 *in_dst,
	utf32 (*string_to_utf32_character)(t_character const *src, t_character const **out_next), long in_buffer_count);

static bool utf32_has_Lu_property(utf32 character);
static bool utf32_has_Ll_property(utf32 character);
static bool utf32_has_Lt_property(utf32 character);
static bool utf32_has_Lm_property(utf32 character);
static bool utf32_has_Lo_property(utf32 character);
static bool utf32_has_Nl_property(utf32 character);
static bool utf32_has_other_id_start_property(utf32 character);
static bool utf32_has_Mn_property(utf32 character);
static bool utf32_has_Mc_property(utf32 character);
static bool utf32_has_Nd_property(utf32 character);
static bool utf32_has_Pc_property(utf32 character);
static bool utf32_has_other_alphabetic_property(utf32 character);
static bool utf32_is_east_asian_character(utf32 character);
static bool utf32_is_non_beginning_character(utf32 character);
static bool utf32_is_non_ending_character(utf32 character);
static long e_utf32_character_to_utf8_string(e_utf32 utf32_character, utf8 *dst, long buffer_count);

/* ---------- globals */

static bool g_escape_characters_enabled = true;

/* ---------- code */

int ustrcmp(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 96, string1 != NULL);
	match_assert(THIS_FILE, 97, string2 != NULL);

	int result = wcscmp(string1, string2);

	return result;
}

unsigned int ustrlen(wchar_t const *string)
{
	match_assert(THIS_FILE, 138, string != NULL);

	unsigned int size = wcslen(string);

	return size;
}

unsigned int ustrnlen(wchar_t const *string, long count)
{
	unsigned int size;

	match_assert(THIS_FILE, 155, string != NULL);

	for (size = 0; size < count && string[size] != 0; size++)
	{
	}

	return size;
}

wchar_t *ustrchr(wchar_t const *string, wchar_t c)
{
	wchar_t *result = (wchar_t *)wcschr(string, c);

	return result;
}

int ustrcoll(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 192, string1 != NULL);
	match_assert(THIS_FILE, 193, string2 != NULL);

	int result = wcscoll(string1, string2);

	return result;
}

unsigned int ustrcspn(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 210, string != NULL);
	match_assert(THIS_FILE, 211, character_set != NULL);

	unsigned int result = wcscspn(string, character_set);

	return result;
}

wchar_t *ustrnzcat(wchar_t *dest, wchar_t const *src, long count)
{
	wchar_t *pos;

	match_assert(THIS_FILE, 243, dest != NULL);
	match_assert(THIS_FILE, 244, src != NULL);

	for (pos = dest; *pos != 0; pos++)
	{
		count--;
	}

	while (*src != 0 && count > 1)
	{
		*pos = *src;
		pos++;
		src++;
		count--;
	}

	*pos = 0;

	return dest;
}

int ustrncmp(wchar_t const *string1, wchar_t const *string2, long count)
{
	match_assert(THIS_FILE, 274, string1 != NULL);
	match_assert(THIS_FILE, 275, string2 != NULL);

	int result = wcsncmp(string1, string2, count);

	return result;
}

wchar_t *ustrnzcpy(wchar_t *dest, wchar_t const *src, long count)
{
	match_assert(THIS_FILE, 344, dest != NULL);
	match_assert(THIS_FILE, 345, src != NULL);
	match_assert(THIS_FILE, 346, count > 0);

	wcsncpy_s(dest, count, src, _TRUNCATE);

	return dest;
}

wchar_t *ustrpbrk(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 357, string != NULL);
	match_assert(THIS_FILE, 358, character_set != NULL);

	wchar_t *result = (wchar_t *)wcspbrk(string, character_set);

	return result;
}

wchar_t *ustrrchr(wchar_t const *string, wchar_t c)
{
	match_assert(THIS_FILE, 392, string != NULL);

	wchar_t *result = (wchar_t *)wcsrchr(string, c);

	return result;
}

unsigned int ustrspn(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 416, string != NULL);
	match_assert(THIS_FILE, 417, character_set != NULL);

	unsigned int result = wcsspn(string, character_set);

	return result;
}

wchar_t *ustrstr(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 450, string != NULL);
	match_assert(THIS_FILE, 451, character_set != NULL);

	wchar_t *result = (wchar_t *)wcsstr(string, character_set);

	return result;
}

unsigned int ustrxfrm(wchar_t *dest, wchar_t const *src, long count)
{
	match_assert(THIS_FILE, 534, dest != NULL);
	match_assert(THIS_FILE, 535, src != NULL);

	unsigned int result = wcsxfrm(dest, src, count);

	return result;
}

wchar_t *ustrnlwr(wchar_t *string, long count)
{
	wchar_t *p;

	match_assert(THIS_FILE, 553, string!=NULL);

	for (p = string; *p != 0 && count >= 0; p++, count--)
	{
		*p = utolower(*p);
	}

	return string;
}

wchar_t *ustrnupr(wchar_t *string, long count)
{
	wchar_t *p;

	match_assert(THIS_FILE, 569, string!=NULL);

	for (p = string; *p != 0 && count >= 0; p++, count--)
	{
		*p = utoupper(*p);
	}

	return string;
}

int ustricmp(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 585, string1 != NULL);
	match_assert(THIS_FILE, 586, string2 != NULL);

	int result = _wcsicmp(string1, string2);

	return result;
}

int ustrnicmp(wchar_t const *string1, wchar_t const *string2, long count)
{
	match_assert(THIS_FILE, 632, string1 != NULL);
	match_assert(THIS_FILE, 633, string2 != NULL);

	int result = _wcsnicmp(string1, string2, count);

	return result;
}

int uisalpha(wchar_t c)
{
	return iswalpha(c);
}

int uisupper(wchar_t c)
{
	return iswupper(c);
}

int uislower(wchar_t c)
{
	return iswlower(c);
}

int uisdigit(wchar_t c)
{
	return iswdigit(c);
}

int uisxdigit(wchar_t c)
{
	return iswxdigit(c);
}

int uisspace(wchar_t c)
{
	return iswspace(c);
}

int uispunct(wchar_t c)
{
	return iswpunct(c);
}

int uisalnum(wchar_t c)
{
	return iswalnum(c);
}

int uisprint(wchar_t c)
{
	return iswprint(c);
}

int uisgraph(wchar_t c)
{
	return iswgraph(c);
}

int uiscntrl(wchar_t c)
{
	return iswcntrl(c);
}

wchar_t utoupper(wchar_t c)
{
	if (c >= 'a' && c <= 'z')
	{
		c += 'A';
		c -= 'a';
	}
	else if (c <= k_maximum_ascii_character)
	{
	}
	else
	{
		long character = c;

		switch (c)
		{
		case _unicode_character_latin_small_letter_e_with_acute:
			character = _unicode_character_latin_capital_letter_e_with_acute;
			break;
		case _unicode_character_latin_small_letter_o_with_acute:
			character = _unicode_character_latin_capital_letter_o_with_acute;
			break;
		}

		c = (wchar_t)character;
	}

	return c;
}

int utolower(wchar_t c)
{
	return towlower(c);
}

wchar_t ufgetc(FILE *stream)
{
	match_assert(THIS_FILE, 834, stream != NULL);

	return fgetwc(stream);
}

wchar_t ufputc(wchar_t c, FILE *stream)
{
	match_assert(THIS_FILE, 846, stream != NULL);

	return fputwc(c, stream);
}

wchar_t uungetc(wchar_t c, FILE *stream)
{
	match_assert(THIS_FILE, 858, stream != NULL);

	return ungetwc(c, stream);
}

wchar_t *ufgets(wchar_t *string, int size, FILE *stream)
{
	match_assert(THIS_FILE, 871, string != NULL);

	return fgetws(string, size, stream);
}

int ufputs(wchar_t const *string, FILE *stream)
{
	match_assert(THIS_FILE, 884, string != NULL);

	return fputws(string, stream);
}

wchar_t *ugets(wchar_t *string, long size)
{
	match_assert(THIS_FILE, 897, string != NULL);
	check_destination_buffer(string);
	return _getws_s(string, size);
}

int uputs(wchar_t const *string)
{
	match_assert(THIS_FILE, 911, string != NULL);

	return _putws(string);
}

int ufprintf(FILE *stream, wchar_t const *format, ...)
{
	int result;
	va_list ap;

	match_assert(THIS_FILE, 926, stream != NULL);
	match_assert(THIS_FILE, 927, format != NULL);

	va_start(ap, format);
	result = vfwprintf(stream, format, ap);
	va_end(ap);

	return result;
}

int uprintf(wchar_t const *format, ...)
{
	int result;
	va_list ap;

	match_assert(THIS_FILE, 949, format != NULL);

	va_start(ap, format);
	result = vwprintf(format, ap);
	va_end(ap);

	return result;
}

int usnzprintf(wchar_t *string, long size, wchar_t const *format, ...)
{
	int result;
	va_list ap;

	match_assert(THIS_FILE, 1000, string != NULL);
	match_assert(THIS_FILE, 1001, size > 0);
	check_destination_buffer(string);

	va_start(ap, format);
	result = _vsnwprintf_s(string, size - 1, _TRUNCATE, format, ap);
	va_end(ap);

	return result;
}

int uvfprintf(FILE *stream, wchar_t const *format, char *args)
{
	match_assert(THIS_FILE, 1025, stream != NULL);
	match_assert(THIS_FILE, 1026, format != NULL);

	return vfwprintf(stream, format, args);
}

int uvprintf(wchar_t const *format, char *args)
{
	match_assert(THIS_FILE, 1039, format != NULL);

	return vwprintf(format, args);
}

int uvsnzprintf(wchar_t *string, long size, wchar_t const *format, char *args)
{
	int result = 0;

	match_assert(THIS_FILE, 1054, string && format);
	match_assert(THIS_FILE, 1055, size>0);
	check_destination_buffer(string);

	result = _vsnwprintf_s(string, size - 1, _TRUNCATE, format, args);

	return result;
}

FILE *ufdopen(int fd, wchar_t const *path)
{
	match_assert(THIS_FILE, 1099, path != NULL);

	return _wfdopen(fd, path);
}

FILE *ufopen(wchar_t const *path, wchar_t const *mode)
{
	match_assert(THIS_FILE, 1111, path != NULL);
	match_assert(THIS_FILE, 1112, mode != NULL);

	FILE *f;

	return _wfopen_s(&f, path, mode) == 0 ? f : NULL;
}

int ufclose(FILE *stream)
{
	match_assert(THIS_FILE, 1124, stream != NULL);

	return fclose(stream);
}

FILE *ufreopen(wchar_t const *path, wchar_t const *mode, FILE *stream)
{
	match_assert(THIS_FILE, 1134, path != NULL);
	match_assert(THIS_FILE, 1135, mode != NULL);

	FILE *f;

	return _wfreopen_s(&f, path, mode, stream) == 0 ? f : NULL;
}

void uperror(wchar_t const *string)
{
	match_assert(THIS_FILE, 1147, string != NULL);

	_wperror(string);
}

FILE *upopen(wchar_t const *command, wchar_t const *mode)
{
	match_assert(THIS_FILE, 1158, command != NULL);
	match_assert(THIS_FILE, 1159, mode != NULL);

	return _wpopen(command, mode);
}

int uremove(wchar_t const *path)
{
	match_assert(THIS_FILE, 1175, path != NULL);

	return _wremove(path);
}

int utmpnam(wchar_t *string, long size)
{
	return _wtmpnam_s(string, size) == 0;
}

long ustrtol(wchar_t const *nptr, wchar_t **endptr, int base)
{
	match_assert(THIS_FILE, 1200, nptr != NULL);

	return wcstol(nptr, endptr, base);
}

unsigned long ustrtoul(wchar_t const *nptr, wchar_t **endptr, int base)
{
	match_assert(THIS_FILE, 1218, nptr != NULL);

	return wcstoul(nptr, endptr, base);
}

double ustrtod(wchar_t const *nptr, wchar_t **endptr)
{
	match_assert(THIS_FILE, 1235, nptr != NULL);

	return wcstod(nptr, endptr);
}

int uatoi(wchar_t const *string)
{
	match_assert(THIS_FILE, 1253, string != NULL);

	return _wtoi(string);
}

void wchar_string_to_ascii_string(wchar_t const *in_src, char *in_dst, long in_buffer_count)
{
	wchar_t const *src = in_src;
	char *dst = in_dst;
	long buffer_count = in_buffer_count;

	match_assert(THIS_FILE, 1272, ((void *)src) != ((void *)dst));

	while (buffer_count > 0)
	{
		wchar_t character = *src;

		if (buffer_count == 1)
		{
			*dst = 0;
		}
		else if (character <= k_maximum_ascii_character)
		{
			*dst = (char)character;
		}
		else
		{
			*dst = '?';
		}

		src++;
		dst++;
		buffer_count--;

		if (character == 0)
		{
			break;
		}
	}
}

void unicode_set_escape_characters_enabled(bool enabled)
{
	g_escape_characters_enabled = enabled;
}

bool unicode_get_escape_characters_enabled(void)
{
	return g_escape_characters_enabled;
}

/* Doubles every escape character, so that the text is shown as it is. */
void wchar_string_escape(wchar_t *dst, long dst_count, wchar_t const *src, long src_count)
{
	long dst_index = 0;

	if (dst_count <= 0)
	{
		return;
	}

	for (long src_index = 0; src_index < src_count && dst_index < dst_count; src_index++, dst_index++)
	{
		if (src[src_index] == k_escape_character)
		{
			if (dst_index < dst_count - 2)
			{
				dst[dst_index] = k_escape_character;
				dst_index++;
				dst[dst_index] = k_escape_character;
			}
			else
			{
				dst[dst_index] = 0;
				break;
			}
		}
		else
		{
			dst[dst_index] = src[src_index];
		}
	}

	if (dst_index < dst_count)
	{
		dst[dst_index] = 0;
	}
	dst[dst_count - 1] = 0;
}

/* Is there an escape character that is not doubled? */
bool wchar_string_has_escape_sequence(wchar_t const *string, long count)
{
	bool result = false;

	for (long index = 0; index < count - 1; index++)
	{
		if (string[index] == k_escape_character)
		{
			if (string[index + 1] != k_escape_character)
			{
				result = true;
				break;
			}
			else
			{
				index++;
			}
		}
	}

	return result;
}

utf32 ascii_string_to_utf32_character(char const *in_src, char const **out_next)
{
	char const *src = in_src;
	char const *next = src + 1;
	utf32 result;
	byte unsigned_ascii_char = *src;

	result.character = _unicode_end_of_string;

	if (unsigned_ascii_char == k_escape_character)
	{
		bool found_escape_character = false;
		wchar_t escape_character = src[1];

		result = wchar_escape_character_to_utf32(escape_character, &found_escape_character);

		if (found_escape_character)
		{
			next++;
		}
	}
	else if (unsigned_ascii_char <= k_maximum_ascii_character)
	{
		result.character = (e_utf32)unsigned_ascii_char;
	}
	else
	{
		result.character = _unicode_character_not_found;
	}

	match_assert(THIS_FILE, 1475, out_next != NULL);
	*out_next = next;

	return result;
}

static utf32 wchar_escape_character_to_utf32(wchar_t character, bool *out_found_escape_character)
{
	utf32 result;
	bool found_escape_character = false;

	match_assert(THIS_FILE, 1322, out_found_escape_character!= NULL);

	s_escape_character ascii_escape_table[] =
	{
		{ k_escape_character, (e_utf32)k_escape_character },
		{ 'l', _unicode_private_use_justification_left },
		{ 'r', _unicode_private_use_justification_right },
		{ 'c', _unicode_private_use_justification_center },
		{ 'n', _unicode_end_of_line },
		{ 't', _unicode_end_of_column },
		{ 0, _unicode_end_of_string }
	};

	result.character = (e_utf32)k_escape_character;

	if (g_escape_characters_enabled)
	{
		for (long escape_code_index = 0; ascii_escape_table[escape_code_index].wchar_character != 0; escape_code_index++)
		{
			if (character == ascii_escape_table[escape_code_index].wchar_character)
			{
				found_escape_character = true;
				result.character = ascii_escape_table[escape_code_index].unicode_character;
				break;
			}
		}

		if (!found_escape_character && character != 0)
		{
			static unsigned long next_allowed_error = 0;
			unsigned long current_time = system_milliseconds();

			if (current_time > next_allowed_error)
			{
				unsigned long const error_interval = 60000;

				next_allowed_error = current_time + error_interval;
				error(_error_silent, "found an unknown escape sequence '|%c'", character);
			}
		}
	}

	*out_found_escape_character = found_escape_character;

	return result;
}

utf32 wchar_string_to_utf32_character(wchar_t const *in_src, wchar_t const **out_next)
{
	wchar_t const *src = in_src;
	wchar_t const *next = src + 1;
	utf32 result;
	wchar_t character = *src;

	result.character = _unicode_end_of_string;

	if (character == k_escape_character)
	{
		bool found_escape_character = false;
		wchar_t escape_character = src[1];

		result = wchar_escape_character_to_utf32(escape_character, &found_escape_character);

		if (found_escape_character)
		{
			next++;
		}
	}
	else
	{
		word unsigned_character = character;

		result.character = (e_utf32)unsigned_character;
	}

	match_assert(THIS_FILE, 1513, out_next != NULL);
	*out_next = next;

	return result;
}

static bool utf8_character_get_encoding_size(char first_character, long *encoding_size)
{
	unsigned long const mask_high_1_bits = 0x80;
	unsigned long const mask_high_3_bits = 0xE0;
	unsigned long const mask_high_4_bits = 0xF0;
	unsigned long const mask_high_5_bits = 0xF8;
	bool valid = true;

	*encoding_size = 1;
	if ((first_character & mask_high_1_bits) == 0)
	{
		*encoding_size = 1;
	}
	else if ((first_character & mask_high_3_bits) == 0xC0)
	{
		*encoding_size = 2;
	}
	else if ((first_character & mask_high_4_bits) == 0xE0)
	{
		*encoding_size = 3;
	}
	else if ((first_character & mask_high_5_bits) == 0xF0)
	{
		*encoding_size = 4;
	}
	else
	{
		valid = false;
	}

	return valid;
}

utf32 utf8_string_to_utf32_character(char const *in_src, char const **out_next)
{
	utf8 const *src = (utf8 const *)in_src;
	utf8 const *next = src + 1;
	utf32 result;
	unsigned long character = src[0].character;
	bool valid = true;

	result.character = _unicode_end_of_string;

	if (character == k_escape_character)
	{
		bool found_escape_character = false;
		byte escape_character = src[1].character;

		result = wchar_escape_character_to_utf32((char)escape_character, &found_escape_character);

		if (found_escape_character)
		{
			next++;
		}
	}
	else
	{
		long encoding_size = 1;

		if (!utf8_character_get_encoding_size(src[0].character, &encoding_size))
		{
			result.character = _unicode_character_not_found;
		}
		else
		{
			unsigned long const mask_high_2_bits = 0xC0;
			unsigned long const mask_high_3_bits = 0xE0;
			unsigned long const mask_high_4_bits = 0xF0;
			unsigned long const mask_high_5_bits = 0xF8;

			valid = true;
			character = src[0].character;

			switch (encoding_size)
			{
			case 1:
				character = src[0].character;
				break;
			case 2:
				character = src[0].character & ~mask_high_3_bits;
				break;
			case 3:
				character = src[0].character & ~mask_high_4_bits;
				break;
			case 4:
				character = src[0].character & ~mask_high_5_bits;
				break;
			default:
				match_unreachable(THIS_FILE, 1619);
			}

			for (long pair_index = 1; valid && pair_index < encoding_size; pair_index++)
			{
				unsigned long current_character = src[pair_index].character;

				character <<= 6;
				character |= current_character & ~mask_high_2_bits;

				if ((current_character & mask_high_2_bits) != 0x80)
				{
					valid = false;
				}
			}
		}

		if (valid)
		{
			next += PIN(encoding_size, 1, 4) - 1;
			result.raw_character = character;
		}
	}

	match_assert(THIS_FILE, 1642, out_next != NULL);
	*out_next = (char const *)next;

	return result;
}

void ascii_string_to_utf32_string(char const *src, utf32 *dst, long buffer_count)
{
	string_to_utf32_string<char>(src, dst, ascii_string_to_utf32_character, buffer_count);
}

void wchar_string_to_utf32_string(wchar_t const *src, utf32 *dst, long buffer_count)
{
	string_to_utf32_string<wchar_t>(src, dst, wchar_string_to_utf32_character, buffer_count);
}

void utf8_string_to_utf32_string(char const *src, utf32 *dst, long buffer_count)
{
	string_to_utf32_string<char>(src, dst, utf8_string_to_utf32_character, buffer_count);
}

void ascii_string_to_wchar_string(char const *in_src, wchar_t *in_dst, long in_buffer_count)
{
	char const *src = in_src;
	wchar_t *dst = in_dst;
	long buffer_count = in_buffer_count;

	while (buffer_count > 0)
	{
		byte unsigned_curr_src = *src;

		if (buffer_count == 1)
		{
			*dst = 0;
		}
		else if (unsigned_curr_src <= k_maximum_ascii_character)
		{
			*dst = *src;
		}
		else
		{
			*dst = _unicode_character_not_found;
		}

		if (*src == 0)
		{
			break;
		}

		dst++;
		src++;
		buffer_count--;
	}
}

long utf32_character_to_utf16_string(utf32 src, utf16 *dst, long buffer_count)
{
	long characters_written = 0;
	unsigned long U = src.raw_character;

	if (U >= 0 && U <= k_last_unicode_character)
	{
		if (U < k_first_supplementary_character)
		{
			if (buffer_count >= 1 && dst != NULL)
			{
				dst[0].character = (word)U;
			}

			characters_written = 1;
		}
		else
		{
			U -= k_first_supplementary_character;

			unsigned long w1 = k_first_high_surrogate;
			unsigned long w2 = k_first_low_surrogate;

			w1 |= (U >> k_surrogate_bits) & MASK(k_surrogate_bits);
			w2 |= U & MASK(k_surrogate_bits);

			if (dst != NULL && buffer_count >= 1)
			{
				dst[0].character = (word)w1;

				if (buffer_count >= 2)
				{
					dst[1].character = (word)w2;
				}
			}

			characters_written = 2;
		}
	}

	return characters_written;
}

utf32 utf16_string_to_utf32_character(utf16 const *src, utf16 const **next)
{
	utf32 result;
	unsigned long w1;

	match_assert(THIS_FILE, 1873, NULL != src);

	result.character = _unicode_end_of_string;
	w1 = src->character;

	if (w1 == 0)
	{
	}
	else if (w1 < k_first_high_surrogate || w1 > k_last_low_surrogate)
	{
		result.raw_character = w1;
		src++;
	}
	else if (w1 < k_first_high_surrogate || w1 > k_last_high_surrogate)
	{
		src++;
	}
	else
	{
		unsigned long w2 = src[1].character;

		if (w2 < k_first_low_surrogate || w2 > k_last_low_surrogate)
		{
			src++;
		}
		else
		{
			match_assert(THIS_FILE, 1915, sizeof(w1) == 4);

			/* the original does not add k_first_supplementary_character */
			result.raw_character = ((w1 & MASK(k_surrogate_bits)) << k_surrogate_bits) | (w2 & MASK(k_surrogate_bits));
			src += 2;
		}
	}

	if (next != NULL)
	{
		*next = src;
	}

	return result;
}

bool utf32_in_list(utf32 character, s_utf32_range const *list, long count)
{
	word value = (word)character.character;
	bool result = false;
	long low = 0;
	long high = count - 1;

	match_assert(THIS_FILE, 1949, (character.character >= 0) && (character.character <= 0xFFFF));

	while (low <= high)
	{
		long middle = (low + high) / 2;
		s_utf32_range const *middle_range = &list[middle];

		match_assert(THIS_FILE, 1956, (low >= 0) && (low <= (count - 1)));
		match_assert(THIS_FILE, 1957, (middle >= 0) && (middle <= (count - 1)));
		match_assert(THIS_FILE, 1958, (high >= 0) && (high <= (count - 1)));

		if (value < middle_range->start)
		{
			high = middle - 1;
		}
		else if (value > middle_range->end)
		{
			low = middle + 1;
		}
		else
		{
			match_assert(THIS_FILE, 1970, (value >= middle_range->start) && (value <= middle_range->end));

			result = true;
			break;
		}
	}

	return result;
}

bool utf32_is_white_space(utf32 character)
{
	static s_utf32_range const white_space_ranges[] =
	{
		{ 0x0009, 0x000D }, { 0x0020, 0x0020 }, { 0x0085, 0x0085 }, { 0x00A0, 0x00A0 },
		{ 0x1680, 0x1680 }, { 0x180E, 0x180E }, { 0x2000, 0x200A }, { 0x2028, 0x2028 },
		{ 0x2029, 0x2029 }, { 0x202F, 0x202F }, { 0x205F, 0x205F }, { 0x3000, 0x3000 }
	};

	return utf32_in_list(character, white_space_ranges, NUMBEROF(white_space_ranges));
}

bool utf32_is_id_start(utf32 character)
{
	bool result = false;

	result |= utf32_has_Lu_property(character);
	result |= utf32_has_Ll_property(character);
	result |= utf32_has_Lt_property(character);
	result |= utf32_has_Lm_property(character);
	result |= utf32_has_Lo_property(character);
	result |= utf32_has_Nl_property(character);
	result |= utf32_has_other_id_start_property(character);

	return result;
}

static bool utf32_has_Lu_property(utf32 character)
{
	static s_utf32_range const Lu_ranges[] =
	{
		{ 0x0041, 0x005A }, { 0x00C0, 0x00D6 }, { 0x00D8, 0x00DE }, { 0x0100, 0x0100 },
		{ 0x0102, 0x0102 }, { 0x0104, 0x0104 }, { 0x0106, 0x0106 }, { 0x0108, 0x0108 },
		{ 0x010A, 0x010A }, { 0x010C, 0x010C }, { 0x010E, 0x010E }, { 0x0110, 0x0110 },
		{ 0x0112, 0x0112 }, { 0x0114, 0x0114 }, { 0x0116, 0x0116 }, { 0x0118, 0x0118 },
		{ 0x011A, 0x011A }, { 0x011C, 0x011C }, { 0x011E, 0x011E }, { 0x0120, 0x0120 },
		{ 0x0122, 0x0122 }, { 0x0124, 0x0124 }, { 0x0126, 0x0126 }, { 0x0128, 0x0128 },
		{ 0x012A, 0x012A }, { 0x012C, 0x012C }, { 0x012E, 0x012E }, { 0x0130, 0x0130 },
		{ 0x0132, 0x0132 }, { 0x0134, 0x0134 }, { 0x0136, 0x0136 }, { 0x0139, 0x0139 },
		{ 0x013B, 0x013B }, { 0x013D, 0x013D }, { 0x013F, 0x013F }, { 0x0141, 0x0141 },
		{ 0x0143, 0x0143 }, { 0x0145, 0x0145 }, { 0x0147, 0x0147 }, { 0x014A, 0x014A },
		{ 0x014C, 0x014C }, { 0x014E, 0x014E }, { 0x0150, 0x0150 }, { 0x0152, 0x0152 },
		{ 0x0154, 0x0154 }, { 0x0156, 0x0156 }, { 0x0158, 0x0158 }, { 0x015A, 0x015A },
		{ 0x015C, 0x015C }, { 0x015E, 0x015E }, { 0x0160, 0x0160 }, { 0x0162, 0x0162 },
		{ 0x0164, 0x0164 }, { 0x0166, 0x0166 }, { 0x0168, 0x0168 }, { 0x016A, 0x016A },
		{ 0x016C, 0x016C }, { 0x016E, 0x016E }, { 0x0170, 0x0170 }, { 0x0172, 0x0172 },
		{ 0x0174, 0x0174 }, { 0x0176, 0x0176 }, { 0x0178, 0x0179 }, { 0x017B, 0x017B },
		{ 0x017D, 0x017D }, { 0x0181, 0x0182 }, { 0x0184, 0x0184 }, { 0x0186, 0x0187 },
		{ 0x0189, 0x018B }, { 0x018E, 0x0191 }, { 0x0193, 0x0194 }, { 0x0196, 0x0198 },
		{ 0x019C, 0x019D }, { 0x019F, 0x01A0 }, { 0x01A2, 0x01A2 }, { 0x01A4, 0x01A4 },
		{ 0x01A6, 0x01A7 }, { 0x01A9, 0x01A9 }, { 0x01AC, 0x01AC }, { 0x01AE, 0x01AF },
		{ 0x01B1, 0x01B3 }, { 0x01B5, 0x01B5 }, { 0x01B7, 0x01B8 }, { 0x01BC, 0x01BC },
		{ 0x01C4, 0x01C4 }, { 0x01C7, 0x01C7 }, { 0x01CA, 0x01CA }, { 0x01CD, 0x01CD },
		{ 0x01CF, 0x01CF }, { 0x01D1, 0x01D1 }, { 0x01D3, 0x01D3 }, { 0x01D5, 0x01D5 },
		{ 0x01D7, 0x01D7 }, { 0x01D9, 0x01D9 }, { 0x01DB, 0x01DB }, { 0x01DE, 0x01DE },
		{ 0x01E0, 0x01E0 }, { 0x01E2, 0x01E2 }, { 0x01E4, 0x01E4 }, { 0x01E6, 0x01E6 },
		{ 0x01E8, 0x01E8 }, { 0x01EA, 0x01EA }, { 0x01EC, 0x01EC }, { 0x01EE, 0x01EE },
		{ 0x01F1, 0x01F1 }, { 0x01F4, 0x01F4 }, { 0x01F6, 0x01F8 }, { 0x01FA, 0x01FA },
		{ 0x01FC, 0x01FC }, { 0x01FE, 0x01FE }, { 0x0200, 0x0200 }, { 0x0202, 0x0202 },
		{ 0x0204, 0x0204 }, { 0x0206, 0x0206 }, { 0x0208, 0x0208 }, { 0x020A, 0x020A },
		{ 0x020C, 0x020C }, { 0x020E, 0x020E }, { 0x0210, 0x0210 }, { 0x0212, 0x0212 },
		{ 0x0214, 0x0214 }, { 0x0216, 0x0216 }, { 0x0218, 0x0218 }, { 0x021A, 0x021A },
		{ 0x021C, 0x021C }, { 0x021E, 0x021E }, { 0x0220, 0x0220 }, { 0x0222, 0x0222 },
		{ 0x0224, 0x0224 }, { 0x0226, 0x0226 }, { 0x0228, 0x0228 }, { 0x022A, 0x022A },
		{ 0x022C, 0x022C }, { 0x022E, 0x022E }, { 0x0230, 0x0230 }, { 0x0232, 0x0232 },
		{ 0x0386, 0x0386 }, { 0x0388, 0x038A }, { 0x038C, 0x038C }, { 0x038E, 0x038F },
		{ 0x0391, 0x03A1 }, { 0x03A3, 0x03AB }, { 0x03D2, 0x03D4 }, { 0x03D8, 0x03D8 },
		{ 0x03DA, 0x03DA }, { 0x03DC, 0x03DC }, { 0x03DE, 0x03DE }, { 0x03E0, 0x03E0 },
		{ 0x03E2, 0x03E2 }, { 0x03E4, 0x03E4 }, { 0x03E6, 0x03E6 }, { 0x03E8, 0x03E8 },
		{ 0x03EA, 0x03EA }, { 0x03EC, 0x03EC }, { 0x03EE, 0x03EE }, { 0x03F4, 0x03F4 },
		{ 0x03F7, 0x03F7 }, { 0x03F9, 0x03FA }, { 0x0400, 0x042F }, { 0x0460, 0x0460 },
		{ 0x0462, 0x0462 }, { 0x0464, 0x0464 }, { 0x0466, 0x0466 }, { 0x0468, 0x0468 },
		{ 0x046A, 0x046A }, { 0x046C, 0x046C }, { 0x046E, 0x046E }, { 0x0470, 0x0470 },
		{ 0x0472, 0x0472 }, { 0x0474, 0x0474 }, { 0x0476, 0x0476 }, { 0x0478, 0x0478 },
		{ 0x047A, 0x047A }, { 0x047C, 0x047C }, { 0x047E, 0x047E }, { 0x0480, 0x0480 },
		{ 0x048A, 0x048A }, { 0x048C, 0x048C }, { 0x048E, 0x048E }, { 0x0490, 0x0490 },
		{ 0x0492, 0x0492 }, { 0x0494, 0x0494 }, { 0x0496, 0x0496 }, { 0x0498, 0x0498 },
		{ 0x049A, 0x049A }, { 0x049C, 0x049C }, { 0x049E, 0x049E }, { 0x04A0, 0x04A0 },
		{ 0x04A2, 0x04A2 }, { 0x04A4, 0x04A4 }, { 0x04A6, 0x04A6 }, { 0x04A8, 0x04A8 },
		{ 0x04AA, 0x04AA }, { 0x04AC, 0x04AC }, { 0x04AE, 0x04AE }, { 0x04B0, 0x04B0 },
		{ 0x04B2, 0x04B2 }, { 0x04B4, 0x04B4 }, { 0x04B6, 0x04B6 }, { 0x04B8, 0x04B8 },
		{ 0x04BA, 0x04BA }, { 0x04BC, 0x04BC }, { 0x04BE, 0x04BE }, { 0x04C0, 0x04C1 },
		{ 0x04C3, 0x04C3 }, { 0x04C5, 0x04C5 }, { 0x04C7, 0x04C7 }, { 0x04C9, 0x04C9 },
		{ 0x04CB, 0x04CB }, { 0x04CD, 0x04CD }, { 0x04D0, 0x04D0 }, { 0x04D2, 0x04D2 },
		{ 0x04D4, 0x04D4 }, { 0x04D6, 0x04D6 }, { 0x04D8, 0x04D8 }, { 0x04DA, 0x04DA },
		{ 0x04DC, 0x04DC }, { 0x04DE, 0x04DE }, { 0x04E0, 0x04E0 }, { 0x04E2, 0x04E2 },
		{ 0x04E4, 0x04E4 }, { 0x04E6, 0x04E6 }, { 0x04E8, 0x04E8 }, { 0x04EA, 0x04EA },
		{ 0x04EC, 0x04EC }, { 0x04EE, 0x04EE }, { 0x04F0, 0x04F0 }, { 0x04F2, 0x04F2 },
		{ 0x04F4, 0x04F4 }, { 0x04F8, 0x04F8 }, { 0x0500, 0x0500 }, { 0x0502, 0x0502 },
		{ 0x0504, 0x0504 }, { 0x0506, 0x0506 }, { 0x0508, 0x0508 }, { 0x050A, 0x050A },
		{ 0x050C, 0x050C }, { 0x050E, 0x050E }, { 0x0531, 0x0556 }, { 0x10A0, 0x10C5 },
		{ 0x1E00, 0x1E00 }, { 0x1E02, 0x1E02 }, { 0x1E04, 0x1E04 }, { 0x1E06, 0x1E06 },
		{ 0x1E08, 0x1E08 }, { 0x1E0A, 0x1E0A }, { 0x1E0C, 0x1E0C }, { 0x1E0E, 0x1E0E },
		{ 0x1E10, 0x1E10 }, { 0x1E12, 0x1E12 }, { 0x1E14, 0x1E14 }, { 0x1E16, 0x1E16 },
		{ 0x1E18, 0x1E18 }, { 0x1E1A, 0x1E1A }, { 0x1E1C, 0x1E1C }, { 0x1E1E, 0x1E1E },
		{ 0x1E20, 0x1E20 }, { 0x1E22, 0x1E22 }, { 0x1E24, 0x1E24 }, { 0x1E26, 0x1E26 },
		{ 0x1E28, 0x1E28 }, { 0x1E2A, 0x1E2A }, { 0x1E2C, 0x1E2C }, { 0x1E2E, 0x1E2E },
		{ 0x1E30, 0x1E30 }, { 0x1E32, 0x1E32 }, { 0x1E34, 0x1E34 }, { 0x1E36, 0x1E36 },
		{ 0x1E38, 0x1E38 }, { 0x1E3A, 0x1E3A }, { 0x1E3C, 0x1E3C }, { 0x1E3E, 0x1E3E },
		{ 0x1E40, 0x1E40 }, { 0x1E42, 0x1E42 }, { 0x1E44, 0x1E44 }, { 0x1E46, 0x1E46 },
		{ 0x1E48, 0x1E48 }, { 0x1E4A, 0x1E4A }, { 0x1E4C, 0x1E4C }, { 0x1E4E, 0x1E4E },
		{ 0x1E50, 0x1E50 }, { 0x1E52, 0x1E52 }, { 0x1E54, 0x1E54 }, { 0x1E56, 0x1E56 },
		{ 0x1E58, 0x1E58 }, { 0x1E5A, 0x1E5A }, { 0x1E5C, 0x1E5C }, { 0x1E5E, 0x1E5E },
		{ 0x1E60, 0x1E60 }, { 0x1E62, 0x1E62 }, { 0x1E64, 0x1E64 }, { 0x1E66, 0x1E66 },
		{ 0x1E68, 0x1E68 }, { 0x1E6A, 0x1E6A }, { 0x1E6C, 0x1E6C }, { 0x1E6E, 0x1E6E },
		{ 0x1E70, 0x1E70 }, { 0x1E72, 0x1E72 }, { 0x1E74, 0x1E74 }, { 0x1E76, 0x1E76 },
		{ 0x1E78, 0x1E78 }, { 0x1E7A, 0x1E7A }, { 0x1E7C, 0x1E7C }, { 0x1E7E, 0x1E7E },
		{ 0x1E80, 0x1E80 }, { 0x1E82, 0x1E82 }, { 0x1E84, 0x1E84 }, { 0x1E86, 0x1E86 },
		{ 0x1E88, 0x1E88 }, { 0x1E8A, 0x1E8A }, { 0x1E8C, 0x1E8C }, { 0x1E8E, 0x1E8E },
		{ 0x1E90, 0x1E90 }, { 0x1E92, 0x1E92 }, { 0x1E94, 0x1E94 }, { 0x1EA0, 0x1EA0 },
		{ 0x1EA2, 0x1EA2 }, { 0x1EA4, 0x1EA4 }, { 0x1EA6, 0x1EA6 }, { 0x1EA8, 0x1EA8 },
		{ 0x1EAA, 0x1EAA }, { 0x1EAC, 0x1EAC }, { 0x1EAE, 0x1EAE }, { 0x1EB0, 0x1EB0 },
		{ 0x1EB2, 0x1EB2 }, { 0x1EB4, 0x1EB4 }, { 0x1EB6, 0x1EB6 }, { 0x1EB8, 0x1EB8 },
		{ 0x1EBA, 0x1EBA }, { 0x1EBC, 0x1EBC }, { 0x1EBE, 0x1EBE }, { 0x1EC0, 0x1EC0 },
		{ 0x1EC2, 0x1EC2 }, { 0x1EC4, 0x1EC4 }, { 0x1EC6, 0x1EC6 }, { 0x1EC8, 0x1EC8 },
		{ 0x1ECA, 0x1ECA }, { 0x1ECC, 0x1ECC }, { 0x1ECE, 0x1ECE }, { 0x1ED0, 0x1ED0 },
		{ 0x1ED2, 0x1ED2 }, { 0x1ED4, 0x1ED4 }, { 0x1ED6, 0x1ED6 }, { 0x1ED8, 0x1ED8 },
		{ 0x1EDA, 0x1EDA }, { 0x1EDC, 0x1EDC }, { 0x1EDE, 0x1EDE }, { 0x1EE0, 0x1EE0 },
		{ 0x1EE2, 0x1EE2 }, { 0x1EE4, 0x1EE4 }, { 0x1EE6, 0x1EE6 }, { 0x1EE8, 0x1EE8 },
		{ 0x1EEA, 0x1EEA }, { 0x1EEC, 0x1EEC }, { 0x1EEE, 0x1EEE }, { 0x1EF0, 0x1EF0 },
		{ 0x1EF2, 0x1EF2 }, { 0x1EF4, 0x1EF4 }, { 0x1EF6, 0x1EF6 }, { 0x1EF8, 0x1EF8 },
		{ 0x1F08, 0x1F0F }, { 0x1F18, 0x1F1D }, { 0x1F28, 0x1F2F }, { 0x1F38, 0x1F3F },
		{ 0x1F48, 0x1F4D }, { 0x1F59, 0x1F59 }, { 0x1F5B, 0x1F5B }, { 0x1F5D, 0x1F5D },
		{ 0x1F5F, 0x1F5F }, { 0x1F68, 0x1F6F }, { 0x1FB8, 0x1FBB }, { 0x1FC8, 0x1FCB },
		{ 0x1FD8, 0x1FDB }, { 0x1FE8, 0x1FEC }, { 0x1FF8, 0x1FFB }, { 0x2102, 0x2102 },
		{ 0x2107, 0x2107 }, { 0x210B, 0x210D }, { 0x2110, 0x2112 }, { 0x2115, 0x2115 },
		{ 0x2119, 0x211D }, { 0x2124, 0x2124 }, { 0x2126, 0x2126 }, { 0x2128, 0x2128 },
		{ 0x212A, 0x212D }, { 0x2130, 0x2131 }, { 0x2133, 0x2133 }, { 0x213E, 0x213F },
		{ 0x2145, 0x2145 }, { 0xFF21, 0xFF3A }
	};

	return utf32_in_list(character, Lu_ranges, NUMBEROF(Lu_ranges));
}

static bool utf32_has_Ll_property(utf32 character)
{
	static s_utf32_range const Ll_ranges[] =
	{
		{ 0x0061, 0x007A }, { 0x00AA, 0x00AA }, { 0x00B5, 0x00B5 }, { 0x00BA, 0x00BA },
		{ 0x00DF, 0x00F6 }, { 0x00F8, 0x00FF }, { 0x0101, 0x0101 }, { 0x0103, 0x0103 },
		{ 0x0105, 0x0105 }, { 0x0107, 0x0107 }, { 0x0109, 0x0109 }, { 0x010B, 0x010B },
		{ 0x010D, 0x010D }, { 0x010F, 0x010F }, { 0x0111, 0x0111 }, { 0x0113, 0x0113 },
		{ 0x0115, 0x0115 }, { 0x0117, 0x0117 }, { 0x0119, 0x0119 }, { 0x011B, 0x011B },
		{ 0x011D, 0x011D }, { 0x011F, 0x011F }, { 0x0121, 0x0121 }, { 0x0123, 0x0123 },
		{ 0x0125, 0x0125 }, { 0x0127, 0x0127 }, { 0x0129, 0x0129 }, { 0x012B, 0x012B },
		{ 0x012D, 0x012D }, { 0x012F, 0x012F }, { 0x0131, 0x0131 }, { 0x0133, 0x0133 },
		{ 0x0135, 0x0135 }, { 0x0137, 0x0138 }, { 0x013A, 0x013A }, { 0x013C, 0x013C },
		{ 0x013E, 0x013E }, { 0x0140, 0x0140 }, { 0x0142, 0x0142 }, { 0x0144, 0x0144 },
		{ 0x0146, 0x0146 }, { 0x0148, 0x0149 }, { 0x014B, 0x014B }, { 0x014D, 0x014D },
		{ 0x014F, 0x014F }, { 0x0151, 0x0151 }, { 0x0153, 0x0153 }, { 0x0155, 0x0155 },
		{ 0x0157, 0x0157 }, { 0x0159, 0x0159 }, { 0x015B, 0x015B }, { 0x015D, 0x015D },
		{ 0x015F, 0x015F }, { 0x0161, 0x0161 }, { 0x0163, 0x0163 }, { 0x0165, 0x0165 },
		{ 0x0167, 0x0167 }, { 0x0169, 0x0169 }, { 0x016B, 0x016B }, { 0x016D, 0x016D },
		{ 0x016F, 0x016F }, { 0x0171, 0x0171 }, { 0x0173, 0x0173 }, { 0x0175, 0x0175 },
		{ 0x0177, 0x0177 }, { 0x017A, 0x017A }, { 0x017C, 0x017C }, { 0x017E, 0x0180 },
		{ 0x0183, 0x0183 }, { 0x0185, 0x0185 }, { 0x0188, 0x0188 }, { 0x018C, 0x018D },
		{ 0x0192, 0x0192 }, { 0x0195, 0x0195 }, { 0x0199, 0x019B }, { 0x019E, 0x019E },
		{ 0x01A1, 0x01A1 }, { 0x01A3, 0x01A3 }, { 0x01A5, 0x01A5 }, { 0x01A8, 0x01A8 },
		{ 0x01AA, 0x01AB }, { 0x01AD, 0x01AD }, { 0x01B0, 0x01B0 }, { 0x01B4, 0x01B4 },
		{ 0x01B6, 0x01B6 }, { 0x01B9, 0x01BA }, { 0x01BD, 0x01BF }, { 0x01C6, 0x01C6 },
		{ 0x01C9, 0x01C9 }, { 0x01CC, 0x01CC }, { 0x01CE, 0x01CE }, { 0x01D0, 0x01D0 },
		{ 0x01D2, 0x01D2 }, { 0x01D4, 0x01D4 }, { 0x01D6, 0x01D6 }, { 0x01D8, 0x01D8 },
		{ 0x01DA, 0x01DA }, { 0x01DC, 0x01DD }, { 0x01DF, 0x01DF }, { 0x01E1, 0x01E1 },
		{ 0x01E3, 0x01E3 }, { 0x01E5, 0x01E5 }, { 0x01E7, 0x01E7 }, { 0x01E9, 0x01E9 },
		{ 0x01EB, 0x01EB }, { 0x01ED, 0x01ED }, { 0x01EF, 0x01F0 }, { 0x01F3, 0x01F3 },
		{ 0x01F5, 0x01F5 }, { 0x01F9, 0x01F9 }, { 0x01FB, 0x01FB }, { 0x01FD, 0x01FD },
		{ 0x01FF, 0x01FF }, { 0x0201, 0x0201 }, { 0x0203, 0x0203 }, { 0x0205, 0x0205 },
		{ 0x0207, 0x0207 }, { 0x0209, 0x0209 }, { 0x020B, 0x020B }, { 0x020D, 0x020D },
		{ 0x020F, 0x020F }, { 0x0211, 0x0211 }, { 0x0213, 0x0213 }, { 0x0215, 0x0215 },
		{ 0x0217, 0x0217 }, { 0x0219, 0x0219 }, { 0x021B, 0x021B }, { 0x021D, 0x021D },
		{ 0x021F, 0x021F }, { 0x0221, 0x0221 }, { 0x0223, 0x0223 }, { 0x0225, 0x0225 },
		{ 0x0227, 0x0227 }, { 0x0229, 0x0229 }, { 0x022B, 0x022B }, { 0x022D, 0x022D },
		{ 0x022F, 0x022F }, { 0x0231, 0x0231 }, { 0x0233, 0x0236 }, { 0x0250, 0x02AF },
		{ 0x0390, 0x0390 }, { 0x03AC, 0x03CE }, { 0x03D0, 0x03D1 }, { 0x03D5, 0x03D7 },
		{ 0x03D9, 0x03D9 }, { 0x03DB, 0x03DB }, { 0x03DD, 0x03DD }, { 0x03DF, 0x03DF },
		{ 0x03E1, 0x03E1 }, { 0x03E3, 0x03E3 }, { 0x03E5, 0x03E5 }, { 0x03E7, 0x03E7 },
		{ 0x03E9, 0x03E9 }, { 0x03EB, 0x03EB }, { 0x03ED, 0x03ED }, { 0x03EF, 0x03F3 },
		{ 0x03F5, 0x03F5 }, { 0x03F8, 0x03F8 }, { 0x03FB, 0x03FB }, { 0x0430, 0x045F },
		{ 0x0461, 0x0461 }, { 0x0463, 0x0463 }, { 0x0465, 0x0465 }, { 0x0467, 0x0467 },
		{ 0x0469, 0x0469 }, { 0x046B, 0x046B }, { 0x046D, 0x046D }, { 0x046F, 0x046F },
		{ 0x0471, 0x0471 }, { 0x0473, 0x0473 }, { 0x0475, 0x0475 }, { 0x0477, 0x0477 },
		{ 0x0479, 0x0479 }, { 0x047B, 0x047B }, { 0x047D, 0x047D }, { 0x047F, 0x047F },
		{ 0x0481, 0x0481 }, { 0x048B, 0x048B }, { 0x048D, 0x048D }, { 0x048F, 0x048F },
		{ 0x0491, 0x0491 }, { 0x0493, 0x0493 }, { 0x0495, 0x0495 }, { 0x0497, 0x0497 },
		{ 0x0499, 0x0499 }, { 0x049B, 0x049B }, { 0x049D, 0x049D }, { 0x049F, 0x049F },
		{ 0x04A1, 0x04A1 }, { 0x04A3, 0x04A3 }, { 0x04A5, 0x04A5 }, { 0x04A7, 0x04A7 },
		{ 0x04A9, 0x04A9 }, { 0x04AB, 0x04AB }, { 0x04AD, 0x04AD }, { 0x04AF, 0x04AF },
		{ 0x04B1, 0x04B1 }, { 0x04B3, 0x04B3 }, { 0x04B5, 0x04B5 }, { 0x04B7, 0x04B7 },
		{ 0x04B9, 0x04B9 }, { 0x04BB, 0x04BB }, { 0x04BD, 0x04BD }, { 0x04BF, 0x04BF },
		{ 0x04C2, 0x04C2 }, { 0x04C4, 0x04C4 }, { 0x04C6, 0x04C6 }, { 0x04C8, 0x04C8 },
		{ 0x04CA, 0x04CA }, { 0x04CC, 0x04CC }, { 0x04CE, 0x04CE }, { 0x04D1, 0x04D1 },
		{ 0x04D3, 0x04D3 }, { 0x04D5, 0x04D5 }, { 0x04D7, 0x04D7 }, { 0x04D9, 0x04D9 },
		{ 0x04DB, 0x04DB }, { 0x04DD, 0x04DD }, { 0x04DF, 0x04DF }, { 0x04E1, 0x04E1 },
		{ 0x04E3, 0x04E3 }, { 0x04E5, 0x04E5 }, { 0x04E7, 0x04E7 }, { 0x04E9, 0x04E9 },
		{ 0x04EB, 0x04EB }, { 0x04ED, 0x04ED }, { 0x04EF, 0x04EF }, { 0x04F1, 0x04F1 },
		{ 0x04F3, 0x04F3 }, { 0x04F5, 0x04F5 }, { 0x04F9, 0x04F9 }, { 0x0501, 0x0501 },
		{ 0x0503, 0x0503 }, { 0x0505, 0x0505 }, { 0x0507, 0x0507 }, { 0x0509, 0x0509 },
		{ 0x050B, 0x050B }, { 0x050D, 0x050D }, { 0x050F, 0x050F }, { 0x0561, 0x0587 },
		{ 0x1D00, 0x1D2B }, { 0x1D62, 0x1D6B }, { 0x1E01, 0x1E01 }, { 0x1E03, 0x1E03 },
		{ 0x1E05, 0x1E05 }, { 0x1E07, 0x1E07 }, { 0x1E09, 0x1E09 }, { 0x1E0B, 0x1E0B },
		{ 0x1E0D, 0x1E0D }, { 0x1E0F, 0x1E0F }, { 0x1E11, 0x1E11 }, { 0x1E13, 0x1E13 },
		{ 0x1E15, 0x1E15 }, { 0x1E17, 0x1E17 }, { 0x1E19, 0x1E19 }, { 0x1E1B, 0x1E1B },
		{ 0x1E1D, 0x1E1D }, { 0x1E1F, 0x1E1F }, { 0x1E21, 0x1E21 }, { 0x1E23, 0x1E23 },
		{ 0x1E25, 0x1E25 }, { 0x1E27, 0x1E27 }, { 0x1E29, 0x1E29 }, { 0x1E2B, 0x1E2B },
		{ 0x1E2D, 0x1E2D }, { 0x1E2F, 0x1E2F }, { 0x1E31, 0x1E31 }, { 0x1E33, 0x1E33 },
		{ 0x1E35, 0x1E35 }, { 0x1E37, 0x1E37 }, { 0x1E39, 0x1E39 }, { 0x1E3B, 0x1E3B },
		{ 0x1E3D, 0x1E3D }, { 0x1E3F, 0x1E3F }, { 0x1E41, 0x1E41 }, { 0x1E43, 0x1E43 },
		{ 0x1E45, 0x1E45 }, { 0x1E47, 0x1E47 }, { 0x1E49, 0x1E49 }, { 0x1E4B, 0x1E4B },
		{ 0x1E4D, 0x1E4D }, { 0x1E4F, 0x1E4F }, { 0x1E51, 0x1E51 }, { 0x1E53, 0x1E53 },
		{ 0x1E55, 0x1E55 }, { 0x1E57, 0x1E57 }, { 0x1E59, 0x1E59 }, { 0x1E5B, 0x1E5B },
		{ 0x1E5D, 0x1E5D }, { 0x1E5F, 0x1E5F }, { 0x1E61, 0x1E61 }, { 0x1E63, 0x1E63 },
		{ 0x1E65, 0x1E65 }, { 0x1E67, 0x1E67 }, { 0x1E69, 0x1E69 }, { 0x1E6B, 0x1E6B },
		{ 0x1E6D, 0x1E6D }, { 0x1E6F, 0x1E6F }, { 0x1E71, 0x1E71 }, { 0x1E73, 0x1E73 },
		{ 0x1E75, 0x1E75 }, { 0x1E77, 0x1E77 }, { 0x1E79, 0x1E79 }, { 0x1E7B, 0x1E7B },
		{ 0x1E7D, 0x1E7D }, { 0x1E7F, 0x1E7F }, { 0x1E81, 0x1E81 }, { 0x1E83, 0x1E83 },
		{ 0x1E85, 0x1E85 }, { 0x1E87, 0x1E87 }, { 0x1E89, 0x1E89 }, { 0x1E8B, 0x1E8B },
		{ 0x1E8D, 0x1E8D }, { 0x1E8F, 0x1E8F }, { 0x1E91, 0x1E91 }, { 0x1E93, 0x1E93 },
		{ 0x1E95, 0x1E9B }, { 0x1EA1, 0x1EA1 }, { 0x1EA3, 0x1EA3 }, { 0x1EA5, 0x1EA5 },
		{ 0x1EA7, 0x1EA7 }, { 0x1EA9, 0x1EA9 }, { 0x1EAB, 0x1EAB }, { 0x1EAD, 0x1EAD },
		{ 0x1EAF, 0x1EAF }, { 0x1EB1, 0x1EB1 }, { 0x1EB3, 0x1EB3 }, { 0x1EB5, 0x1EB5 },
		{ 0x1EB7, 0x1EB7 }, { 0x1EB9, 0x1EB9 }, { 0x1EBB, 0x1EBB }, { 0x1EBD, 0x1EBD },
		{ 0x1EBF, 0x1EBF }, { 0x1EC1, 0x1EC1 }, { 0x1EC3, 0x1EC3 }, { 0x1EC5, 0x1EC5 },
		{ 0x1EC7, 0x1EC7 }, { 0x1EC9, 0x1EC9 }, { 0x1ECB, 0x1ECB }, { 0x1ECD, 0x1ECD },
		{ 0x1ECF, 0x1ECF }, { 0x1ED1, 0x1ED1 }, { 0x1ED3, 0x1ED3 }, { 0x1ED5, 0x1ED5 },
		{ 0x1ED7, 0x1ED7 }, { 0x1ED9, 0x1ED9 }, { 0x1EDB, 0x1EDB }, { 0x1EDD, 0x1EDD },
		{ 0x1EDF, 0x1EDF }, { 0x1EE1, 0x1EE1 }, { 0x1EE3, 0x1EE3 }, { 0x1EE5, 0x1EE5 },
		{ 0x1EE7, 0x1EE7 }, { 0x1EE9, 0x1EE9 }, { 0x1EEB, 0x1EEB }, { 0x1EED, 0x1EED },
		{ 0x1EEF, 0x1EEF }, { 0x1EF1, 0x1EF1 }, { 0x1EF3, 0x1EF3 }, { 0x1EF5, 0x1EF5 },
		{ 0x1EF7, 0x1EF7 }, { 0x1EF9, 0x1EF9 }, { 0x1F00, 0x1F07 }, { 0x1F10, 0x1F15 },
		{ 0x1F20, 0x1F27 }, { 0x1F30, 0x1F37 }, { 0x1F40, 0x1F45 }, { 0x1F50, 0x1F57 },
		{ 0x1F60, 0x1F67 }, { 0x1F70, 0x1F7D }, { 0x1F80, 0x1F87 }, { 0x1F90, 0x1F97 },
		{ 0x1FA0, 0x1FA7 }, { 0x1FB0, 0x1FB4 }, { 0x1FB6, 0x1FB7 }, { 0x1FBE, 0x1FBE },
		{ 0x1FC2, 0x1FC4 }, { 0x1FC6, 0x1FC7 }, { 0x1FD0, 0x1FD3 }, { 0x1FD6, 0x1FD7 },
		{ 0x1FE0, 0x1FE7 }, { 0x1FF2, 0x1FF4 }, { 0x1FF6, 0x1FF7 }, { 0x2071, 0x2071 },
		{ 0x207F, 0x207F }, { 0x210A, 0x210A }, { 0x210E, 0x210F }, { 0x2113, 0x2113 },
		{ 0x212F, 0x212F }, { 0x2134, 0x2134 }, { 0x2139, 0x2139 }, { 0x213D, 0x213D },
		{ 0x2146, 0x2149 }, { 0xFB00, 0xFB06 }, { 0xFB13, 0xFB17 }, { 0xFF41, 0xFF5A }
	};

	return utf32_in_list(character, Ll_ranges, NUMBEROF(Ll_ranges));
}

static bool utf32_has_Lt_property(utf32 character)
{
	static s_utf32_range const Lt_ranges[] =
	{
		{ 0x01C5, 0x01C5 }, { 0x01C8, 0x01C8 }, { 0x01CB, 0x01CB }, { 0x01F2, 0x01F2 },
		{ 0x1F88, 0x1F8F }, { 0x1F98, 0x1F9F }, { 0x1FA8, 0x1FAF }, { 0x1FBC, 0x1FBC },
		{ 0x1FCC, 0x1FCC }, { 0x1FFC, 0x1FFC }
	};

	return utf32_in_list(character, Lt_ranges, NUMBEROF(Lt_ranges));
}

static bool utf32_has_Lm_property(utf32 character)
{
	static s_utf32_range const Lm_ranges[] =
	{
		{ 0x02B0, 0x02C1 }, { 0x02C6, 0x02D1 }, { 0x02E0, 0x02E4 }, { 0x02EE, 0x02EE },
		{ 0x037A, 0x037A }, { 0x0559, 0x0559 }, { 0x0640, 0x0640 }, { 0x06E5, 0x06E6 },
		{ 0x0E46, 0x0E46 }, { 0x0EC6, 0x0EC6 }, { 0x17D7, 0x17D7 }, { 0x1843, 0x1843 },
		{ 0x1D2C, 0x1D61 }, { 0x3005, 0x3005 }, { 0x3031, 0x3035 }, { 0x303B, 0x303B },
		{ 0x309D, 0x309E }, { 0x30FC, 0x30FE }, { 0xFF70, 0xFF70 }, { 0xFF9E, 0xFF9F }
	};

	return utf32_in_list(character, Lm_ranges, NUMBEROF(Lm_ranges));
}

static bool utf32_has_Lo_property(utf32 character)
{
	static s_utf32_range const Lo_ranges[] =
	{
		{ 0x01BB, 0x01BB }, { 0x01C0, 0x01C3 }, { 0x05D0, 0x05EA }, { 0x05F0, 0x05F2 },
		{ 0x0621, 0x063A }, { 0x0641, 0x064A }, { 0x066E, 0x066F }, { 0x0671, 0x06D3 },
		{ 0x06D5, 0x06D5 }, { 0x06EE, 0x06EF }, { 0x06FA, 0x06FC }, { 0x06FF, 0x06FF },
		{ 0x0710, 0x0710 }, { 0x0712, 0x072F }, { 0x074D, 0x074F }, { 0x0780, 0x07A5 },
		{ 0x07B1, 0x07B1 }, { 0x0904, 0x0939 }, { 0x093D, 0x093D }, { 0x0950, 0x0950 },
		{ 0x0958, 0x0961 }, { 0x0985, 0x098C }, { 0x098F, 0x0990 }, { 0x0993, 0x09A8 },
		{ 0x09AA, 0x09B0 }, { 0x09B2, 0x09B2 }, { 0x09B6, 0x09B9 }, { 0x09BD, 0x09BD },
		{ 0x09DC, 0x09DD }, { 0x09DF, 0x09E1 }, { 0x09F0, 0x09F1 }, { 0x0A05, 0x0A0A },
		{ 0x0A0F, 0x0A10 }, { 0x0A13, 0x0A28 }, { 0x0A2A, 0x0A30 }, { 0x0A32, 0x0A33 },
		{ 0x0A35, 0x0A36 }, { 0x0A38, 0x0A39 }, { 0x0A59, 0x0A5C }, { 0x0A5E, 0x0A5E },
		{ 0x0A72, 0x0A74 }, { 0x0A85, 0x0A8D }, { 0x0A8F, 0x0A91 }, { 0x0A93, 0x0AA8 },
		{ 0x0AAA, 0x0AB0 }, { 0x0AB2, 0x0AB3 }, { 0x0AB5, 0x0AB9 }, { 0x0ABD, 0x0ABD },
		{ 0x0AD0, 0x0AD0 }, { 0x0AE0, 0x0AE1 }, { 0x0B05, 0x0B0C }, { 0x0B0F, 0x0B10 },
		{ 0x0B13, 0x0B28 }, { 0x0B2A, 0x0B30 }, { 0x0B32, 0x0B33 }, { 0x0B35, 0x0B39 },
		{ 0x0B3D, 0x0B3D }, { 0x0B5C, 0x0B5D }, { 0x0B5F, 0x0B61 }, { 0x0B71, 0x0B71 },
		{ 0x0B83, 0x0B83 }, { 0x0B85, 0x0B8A }, { 0x0B8E, 0x0B90 }, { 0x0B92, 0x0B95 },
		{ 0x0B99, 0x0B9A }, { 0x0B9C, 0x0B9C }, { 0x0B9E, 0x0B9F }, { 0x0BA3, 0x0BA4 },
		{ 0x0BA8, 0x0BAA }, { 0x0BAE, 0x0BB5 }, { 0x0BB7, 0x0BB9 }, { 0x0C05, 0x0C0C },
		{ 0x0C0E, 0x0C10 }, { 0x0C12, 0x0C28 }, { 0x0C2A, 0x0C33 }, { 0x0C35, 0x0C39 },
		{ 0x0C60, 0x0C61 }, { 0x0C85, 0x0C8C }, { 0x0C8E, 0x0C90 }, { 0x0C92, 0x0CA8 },
		{ 0x0CAA, 0x0CB3 }, { 0x0CB5, 0x0CB9 }, { 0x0CBD, 0x0CBD }, { 0x0CDE, 0x0CDE },
		{ 0x0CE0, 0x0CE1 }, { 0x0D05, 0x0D0C }, { 0x0D0E, 0x0D10 }, { 0x0D12, 0x0D28 },
		{ 0x0D2A, 0x0D39 }, { 0x0D60, 0x0D61 }, { 0x0D85, 0x0D96 }, { 0x0D9A, 0x0DB1 },
		{ 0x0DB3, 0x0DBB }, { 0x0DBD, 0x0DBD }, { 0x0DC0, 0x0DC6 }, { 0x0E01, 0x0E30 },
		{ 0x0E32, 0x0E33 }, { 0x0E40, 0x0E45 }, { 0x0E81, 0x0E82 }, { 0x0E84, 0x0E84 },
		{ 0x0E87, 0x0E88 }, { 0x0E8A, 0x0E8A }, { 0x0E8D, 0x0E8D }, { 0x0E94, 0x0E97 },
		{ 0x0E99, 0x0E9F }, { 0x0EA1, 0x0EA3 }, { 0x0EA5, 0x0EA5 }, { 0x0EA7, 0x0EA7 },
		{ 0x0EAA, 0x0EAB }, { 0x0EAD, 0x0EB0 }, { 0x0EB2, 0x0EB3 }, { 0x0EBD, 0x0EBD },
		{ 0x0EC0, 0x0EC4 }, { 0x0EDC, 0x0EDD }, { 0x0F00, 0x0F00 }, { 0x0F40, 0x0F47 },
		{ 0x0F49, 0x0F6A }, { 0x0F88, 0x0F8B }, { 0x1000, 0x1021 }, { 0x1023, 0x1027 },
		{ 0x1029, 0x102A }, { 0x1050, 0x1055 }, { 0x10D0, 0x10F8 }, { 0x1100, 0x1159 },
		{ 0x115F, 0x11A2 }, { 0x11A8, 0x11F9 }, { 0x1200, 0x1206 }, { 0x1208, 0x1246 },
		{ 0x1248, 0x1248 }, { 0x124A, 0x124D }, { 0x1250, 0x1256 }, { 0x1258, 0x1258 },
		{ 0x125A, 0x125D }, { 0x1260, 0x1286 }, { 0x1288, 0x1288 }, { 0x128A, 0x128D },
		{ 0x1290, 0x12AE }, { 0x12B0, 0x12B0 }, { 0x12B2, 0x12B5 }, { 0x12B8, 0x12BE },
		{ 0x12C0, 0x12C0 }, { 0x12C2, 0x12C5 }, { 0x12C8, 0x12CE }, { 0x12D0, 0x12D6 },
		{ 0x12D8, 0x12EE }, { 0x12F0, 0x130E }, { 0x1310, 0x1310 }, { 0x1312, 0x1315 },
		{ 0x1318, 0x131E }, { 0x1320, 0x1346 }, { 0x1348, 0x135A }, { 0x13A0, 0x13F4 },
		{ 0x1401, 0x166C }, { 0x166F, 0x1676 }, { 0x1681, 0x169A }, { 0x16A0, 0x16EA },
		{ 0x1700, 0x170C }, { 0x170E, 0x1711 }, { 0x1720, 0x1731 }, { 0x1740, 0x1751 },
		{ 0x1760, 0x176C }, { 0x176E, 0x1770 }, { 0x1780, 0x17B3 }, { 0x17DC, 0x17DC },
		{ 0x1820, 0x1842 }, { 0x1844, 0x1877 }, { 0x1880, 0x18A8 }, { 0x1900, 0x191C },
		{ 0x1950, 0x196D }, { 0x1970, 0x1974 }, { 0x2135, 0x2138 }, { 0x3006, 0x3006 },
		{ 0x303C, 0x303C }, { 0x3041, 0x3096 }, { 0x309F, 0x309F }, { 0x30A1, 0x30FA },
		{ 0x30FF, 0x30FF }, { 0x3105, 0x312C }, { 0x3131, 0x318E }, { 0x31A0, 0x31B7 },
		{ 0x31F0, 0x31FF }, { 0x3400, 0x3400 }, { 0x4DB5, 0x4DB5 }, { 0x4E00, 0x4E00 },
		{ 0x9FA5, 0x9FA5 }, { 0xA000, 0xA48C }, { 0xAC00, 0xAC00 }, { 0xD7A3, 0xD7A3 },
		{ 0xF900, 0xFA2D }, { 0xFA30, 0xFA6A }, { 0xFB1D, 0xFB1D }, { 0xFB1F, 0xFB28 },
		{ 0xFB2A, 0xFB36 }, { 0xFB38, 0xFB3C }, { 0xFB3E, 0xFB3E }, { 0xFB40, 0xFB41 },
		{ 0xFB43, 0xFB44 }, { 0xFB46, 0xFBB1 }, { 0xFBD3, 0xFD3D }, { 0xFD50, 0xFD8F },
		{ 0xFD92, 0xFDC7 }, { 0xFDF0, 0xFDFB }, { 0xFE70, 0xFE74 }, { 0xFE76, 0xFEFC },
		{ 0xFF66, 0xFF6F }, { 0xFF71, 0xFF9D }, { 0xFFA0, 0xFFBE }, { 0xFFC2, 0xFFC7 },
		{ 0xFFCA, 0xFFCF }, { 0xFFD2, 0xFFD7 }, { 0xFFDA, 0xFFDC }
	};

	return utf32_in_list(character, Lo_ranges, NUMBEROF(Lo_ranges));
}

static bool utf32_has_Nl_property(utf32 character)
{
	static s_utf32_range const Nl_ranges[] =
	{
		{ 0x16EE, 0x16F0 }, { 0x2160, 0x2183 }, { 0x3007, 0x3007 }, { 0x3021, 0x3029 },
		{ 0x3038, 0x303A }
	};

	return utf32_in_list(character, Nl_ranges, NUMBEROF(Nl_ranges));
}

static bool utf32_has_other_id_start_property(utf32 character)
{
	static s_utf32_range const other_id_start_ranges[] =
	{
		{ 0x2118, 0x2118 }, { 0x212E, 0x212E }, { 0x309B, 0x309C }
	};

	return utf32_in_list(character, other_id_start_ranges, NUMBEROF(other_id_start_ranges));
}

bool utf32_is_id_continue(utf32 character)
{
	bool result = false;

	result |= utf32_is_id_start(character);
	result |= utf32_has_Mn_property(character);
	result |= utf32_has_Mc_property(character);
	result |= utf32_has_Nd_property(character);
	result |= utf32_has_Pc_property(character);

	return result;
}

static bool utf32_has_Mn_property(utf32 character)
{
	static s_utf32_range const Mn_ranges[] =
	{
		{ 0x0300, 0x0357 }, { 0x035D, 0x036F }, { 0x0483, 0x0486 }, { 0x0591, 0x05A1 },
		{ 0x05A3, 0x05B9 }, { 0x05BB, 0x05BD }, { 0x05BF, 0x05BF }, { 0x05C1, 0x05C2 },
		{ 0x05C4, 0x05C4 }, { 0x0610, 0x0615 }, { 0x064B, 0x0658 }, { 0x0670, 0x0670 },
		{ 0x06D6, 0x06DC }, { 0x06DF, 0x06E4 }, { 0x06E7, 0x06E8 }, { 0x06EA, 0x06ED },
		{ 0x0711, 0x0711 }, { 0x0730, 0x074A }, { 0x07A6, 0x07B0 }, { 0x0901, 0x0902 },
		{ 0x093C, 0x093C }, { 0x0941, 0x0948 }, { 0x094D, 0x094D }, { 0x0951, 0x0954 },
		{ 0x0962, 0x0963 }, { 0x0981, 0x0981 }, { 0x09BC, 0x09BC }, { 0x09C1, 0x09C4 },
		{ 0x09CD, 0x09CD }, { 0x09E2, 0x09E3 }, { 0x0A01, 0x0A02 }, { 0x0A3C, 0x0A3C },
		{ 0x0A41, 0x0A42 }, { 0x0A47, 0x0A48 }, { 0x0A4B, 0x0A4D }, { 0x0A70, 0x0A71 },
		{ 0x0A81, 0x0A82 }, { 0x0ABC, 0x0ABC }, { 0x0AC1, 0x0AC5 }, { 0x0AC7, 0x0AC8 },
		{ 0x0ACD, 0x0ACD }, { 0x0AE2, 0x0AE3 }, { 0x0B01, 0x0B01 }, { 0x0B3C, 0x0B3C },
		{ 0x0B3F, 0x0B3F }, { 0x0B41, 0x0B43 }, { 0x0B4D, 0x0B4D }, { 0x0B56, 0x0B56 },
		{ 0x0B82, 0x0B82 }, { 0x0BC0, 0x0BC0 }, { 0x0BCD, 0x0BCD }, { 0x0C3E, 0x0C40 },
		{ 0x0C46, 0x0C48 }, { 0x0C4A, 0x0C4D }, { 0x0C55, 0x0C56 }, { 0x0CBC, 0x0CBC },
		{ 0x0CBF, 0x0CBF }, { 0x0CC6, 0x0CC6 }, { 0x0CCC, 0x0CCD }, { 0x0D41, 0x0D43 },
		{ 0x0D4D, 0x0D4D }, { 0x0DCA, 0x0DCA }, { 0x0DD2, 0x0DD4 }, { 0x0DD6, 0x0DD6 },
		{ 0x0E31, 0x0E31 }, { 0x0E34, 0x0E3A }, { 0x0E47, 0x0E4E }, { 0x0EB1, 0x0EB1 },
		{ 0x0EB4, 0x0EB9 }, { 0x0EBB, 0x0EBC }, { 0x0EC8, 0x0ECD }, { 0x0F18, 0x0F19 },
		{ 0x0F35, 0x0F35 }, { 0x0F37, 0x0F37 }, { 0x0F39, 0x0F39 }, { 0x0F71, 0x0F7E },
		{ 0x0F80, 0x0F84 }, { 0x0F86, 0x0F87 }, { 0x0F90, 0x0F97 }, { 0x0F99, 0x0FBC },
		{ 0x0FC6, 0x0FC6 }, { 0x102D, 0x1030 }, { 0x1032, 0x1032 }, { 0x1036, 0x1037 },
		{ 0x1039, 0x1039 }, { 0x1058, 0x1059 }, { 0x1712, 0x1714 }, { 0x1732, 0x1734 },
		{ 0x1752, 0x1753 }, { 0x1772, 0x1773 }, { 0x17B7, 0x17BD }, { 0x17C6, 0x17C6 },
		{ 0x17C9, 0x17D3 }, { 0x17DD, 0x17DD }, { 0x180B, 0x180D }, { 0x18A9, 0x18A9 },
		{ 0x1920, 0x1922 }, { 0x1927, 0x1928 }, { 0x1932, 0x1932 }, { 0x1939, 0x193B },
		{ 0x20D0, 0x20DC }, { 0x20E1, 0x20E1 }, { 0x20E5, 0x20EA }, { 0x302A, 0x302F },
		{ 0x3099, 0x309A }, { 0xFB1E, 0xFB1E }, { 0xFE00, 0xFE0F }, { 0xFE20, 0xFE23 }
	};

	return utf32_in_list(character, Mn_ranges, NUMBEROF(Mn_ranges));
}

static bool utf32_has_Mc_property(utf32 character)
{
	static s_utf32_range const Mc_ranges[] =
	{
		{ 0x0903, 0x0903 }, { 0x093E, 0x0940 }, { 0x0949, 0x094C }, { 0x0982, 0x0983 },
		{ 0x09BE, 0x09C0 }, { 0x09C7, 0x09C8 }, { 0x09CB, 0x09CC }, { 0x09D7, 0x09D7 },
		{ 0x0A03, 0x0A03 }, { 0x0A3E, 0x0A40 }, { 0x0A83, 0x0A83 }, { 0x0ABE, 0x0AC0 },
		{ 0x0AC9, 0x0AC9 }, { 0x0ACB, 0x0ACC }, { 0x0B02, 0x0B03 }, { 0x0B3E, 0x0B3E },
		{ 0x0B40, 0x0B40 }, { 0x0B47, 0x0B48 }, { 0x0B4B, 0x0B4C }, { 0x0B57, 0x0B57 },
		{ 0x0BBE, 0x0BBF }, { 0x0BC1, 0x0BC2 }, { 0x0BC6, 0x0BC8 }, { 0x0BCA, 0x0BCC },
		{ 0x0BD7, 0x0BD7 }, { 0x0C01, 0x0C03 }, { 0x0C41, 0x0C44 }, { 0x0C82, 0x0C83 },
		{ 0x0CBE, 0x0CBE }, { 0x0CC0, 0x0CC4 }, { 0x0CC7, 0x0CC8 }, { 0x0CCA, 0x0CCB },
		{ 0x0CD5, 0x0CD6 }, { 0x0D02, 0x0D03 }, { 0x0D3E, 0x0D40 }, { 0x0D46, 0x0D48 },
		{ 0x0D4A, 0x0D4C }, { 0x0D57, 0x0D57 }, { 0x0D82, 0x0D83 }, { 0x0DCF, 0x0DD1 },
		{ 0x0DD8, 0x0DDF }, { 0x0DF2, 0x0DF3 }, { 0x0F3E, 0x0F3F }, { 0x0F7F, 0x0F7F },
		{ 0x102C, 0x102C }, { 0x1031, 0x1031 }, { 0x1038, 0x1038 }, { 0x1056, 0x1057 },
		{ 0x17B6, 0x17B6 }, { 0x17BE, 0x17C5 }, { 0x17C7, 0x17C8 }, { 0x1923, 0x1926 },
		{ 0x1929, 0x192B }, { 0x1930, 0x1931 }, { 0x1933, 0x1938 }
	};

	return utf32_in_list(character, Mc_ranges, NUMBEROF(Mc_ranges));
}

static bool utf32_has_Nd_property(utf32 character)
{
	static s_utf32_range const Nd_ranges[] =
	{
		{ 0x0030, 0x0039 }, { 0x0660, 0x0669 }, { 0x06F0, 0x06F9 }, { 0x0966, 0x096F },
		{ 0x09E6, 0x09EF }, { 0x0A66, 0x0A6F }, { 0x0AE6, 0x0AEF }, { 0x0B66, 0x0B6F },
		{ 0x0BE7, 0x0BEF }, { 0x0C66, 0x0C6F }, { 0x0CE6, 0x0CEF }, { 0x0D66, 0x0D6F },
		{ 0x0E50, 0x0E59 }, { 0x0ED0, 0x0ED9 }, { 0x0F20, 0x0F29 }, { 0x1040, 0x1049 },
		{ 0x1369, 0x1371 }, { 0x17E0, 0x17E9 }, { 0x1810, 0x1819 }, { 0x1946, 0x194F },
		{ 0xFF10, 0xFF19 }
	};

	return utf32_in_list(character, Nd_ranges, NUMBEROF(Nd_ranges));
}

static bool utf32_has_Pc_property(utf32 character)
{
	static s_utf32_range const Pc_ranges[] =
	{
		{ 0x005F, 0x005F }, { 0x203F, 0x2040 }, { 0x2054, 0x2054 }, { 0x30FB, 0x30FB },
		{ 0xFE33, 0xFE34 }, { 0xFE4D, 0xFE4F }, { 0xFF3F, 0xFF3F }, { 0xFF65, 0xFF65 }
	};

	return utf32_in_list(character, Pc_ranges, NUMBEROF(Pc_ranges));
}

bool utf32_is_alphabetic(utf32 character)
{
	bool result = false;

	result |= utf32_has_Lu_property(character);
	result |= utf32_has_Ll_property(character);
	result |= utf32_has_Lt_property(character);
	result |= utf32_has_Lm_property(character);
	result |= utf32_has_Lo_property(character);
	result |= utf32_has_Nl_property(character);
	result |= utf32_has_other_alphabetic_property(character);

	return result;
}

static bool utf32_has_other_alphabetic_property(utf32 character)
{
	static s_utf32_range const other_alphabetic_ranges[] =
	{
		{ 0x0345, 0x0345 }, { 0x05B0, 0x05B9 }, { 0x05BB, 0x05BD }, { 0x05BF, 0x05BF },
		{ 0x05C1, 0x05C2 }, { 0x05C4, 0x05C4 }, { 0x0610, 0x0615 }, { 0x064B, 0x0657 },
		{ 0x0670, 0x0670 }, { 0x06D6, 0x06DC }, { 0x06E1, 0x06E4 }, { 0x06E7, 0x06E8 },
		{ 0x06ED, 0x06ED }, { 0x0711, 0x0711 }, { 0x0730, 0x073F }, { 0x07A6, 0x07B0 },
		{ 0x0901, 0x0902 }, { 0x0903, 0x0903 }, { 0x093E, 0x0940 }, { 0x0941, 0x0948 },
		{ 0x0949, 0x094C }, { 0x0962, 0x0963 }, { 0x0981, 0x0981 }, { 0x0982, 0x0983 },
		{ 0x09BE, 0x09C0 }, { 0x09C1, 0x09C4 }, { 0x09C7, 0x09C8 }, { 0x09CB, 0x09CC },
		{ 0x09D7, 0x09D7 }, { 0x09E2, 0x09E3 }, { 0x0A01, 0x0A02 }, { 0x0A03, 0x0A03 },
		{ 0x0A3E, 0x0A40 }, { 0x0A41, 0x0A42 }, { 0x0A47, 0x0A48 }, { 0x0A4B, 0x0A4C },
		{ 0x0A70, 0x0A71 }, { 0x0A81, 0x0A82 }, { 0x0A83, 0x0A83 }, { 0x0ABE, 0x0AC0 },
		{ 0x0AC1, 0x0AC5 }, { 0x0AC7, 0x0AC8 }, { 0x0AC9, 0x0AC9 }, { 0x0ACB, 0x0ACC },
		{ 0x0AE2, 0x0AE3 }, { 0x0B01, 0x0B01 }, { 0x0B02, 0x0B03 }, { 0x0B3E, 0x0B3E },
		{ 0x0B3F, 0x0B3F }, { 0x0B40, 0x0B40 }, { 0x0B41, 0x0B43 }, { 0x0B47, 0x0B48 },
		{ 0x0B4B, 0x0B4C }, { 0x0B56, 0x0B56 }, { 0x0B57, 0x0B57 }, { 0x0B82, 0x0B82 },
		{ 0x0BBE, 0x0BBF }, { 0x0BC0, 0x0BC0 }, { 0x0BC1, 0x0BC2 }, { 0x0BC6, 0x0BC8 },
		{ 0x0BCA, 0x0BCC }, { 0x0BD7, 0x0BD7 }, { 0x0C01, 0x0C03 }, { 0x0C3E, 0x0C40 },
		{ 0x0C41, 0x0C44 }, { 0x0C46, 0x0C48 }, { 0x0C4A, 0x0C4C }, { 0x0C55, 0x0C56 },
		{ 0x0C82, 0x0C83 }, { 0x0CBE, 0x0CBE }, { 0x0CBF, 0x0CBF }, { 0x0CC0, 0x0CC4 },
		{ 0x0CC6, 0x0CC6 }, { 0x0CC7, 0x0CC8 }, { 0x0CCA, 0x0CCB }, { 0x0CCC, 0x0CCC },
		{ 0x0CD5, 0x0CD6 }, { 0x0D02, 0x0D03 }, { 0x0D3E, 0x0D40 }, { 0x0D41, 0x0D43 },
		{ 0x0D46, 0x0D48 }, { 0x0D4A, 0x0D4C }, { 0x0D57, 0x0D57 }, { 0x0D82, 0x0D83 },
		{ 0x0DCF, 0x0DD1 }, { 0x0DD2, 0x0DD4 }, { 0x0DD6, 0x0DD6 }, { 0x0DD8, 0x0DDF },
		{ 0x0DF2, 0x0DF3 }, { 0x0E31, 0x0E31 }, { 0x0E34, 0x0E3A }, { 0x0E4D, 0x0E4D },
		{ 0x0EB1, 0x0EB1 }, { 0x0EB4, 0x0EB9 }, { 0x0EBB, 0x0EBC }, { 0x0ECD, 0x0ECD },
		{ 0x0F71, 0x0F7E }, { 0x0F7F, 0x0F7F }, { 0x0F80, 0x0F81 }, { 0x0F90, 0x0F97 },
		{ 0x0F99, 0x0FBC }, { 0x102C, 0x102C }, { 0x102D, 0x1030 }, { 0x1031, 0x1031 },
		{ 0x1032, 0x1032 }, { 0x1036, 0x1036 }, { 0x1038, 0x1038 }, { 0x1056, 0x1057 },
		{ 0x1058, 0x1059 }, { 0x16EE, 0x16F0 }, { 0x1712, 0x1713 }, { 0x1732, 0x1733 },
		{ 0x1752, 0x1753 }, { 0x1772, 0x1773 }, { 0x17B6, 0x17B6 }, { 0x17B7, 0x17BD },
		{ 0x17BE, 0x17C5 }, { 0x17C6, 0x17C6 }, { 0x17C7, 0x17C8 }, { 0x18A9, 0x18A9 },
		{ 0x1920, 0x1922 }, { 0x1923, 0x1926 }, { 0x1927, 0x1928 }, { 0x1929, 0x192B },
		{ 0x1930, 0x1931 }, { 0x1932, 0x1932 }, { 0x1933, 0x1938 }, { 0x2160, 0x2183 },
		{ 0xFB1E, 0xFB1E }
	};

	return utf32_in_list(character, other_alphabetic_ranges, NUMBEROF(other_alphabetic_ranges));
}

bool utf32_can_line_break(utf32 previous_character, utf32 character)
{
	bool can_line_break = false;

	if (previous_character.character != _unicode_end_of_string)
	{
		bool previous_character_is_white_space = utf32_is_white_space(previous_character);
		bool previous_character_is_east_asian = utf32_is_east_asian_character(previous_character);
		bool character_is_east_asian = utf32_is_east_asian_character(character);
		bool character_is_non_beginning = utf32_is_non_beginning_character(character);
		bool previous_character_is_non_ending = utf32_is_non_ending_character(previous_character);
		bool character_is_key_icon = utf32_is_key_icon(character);

		can_line_break = character_is_key_icon ||
			((previous_character_is_white_space || previous_character_is_east_asian || character_is_east_asian) &&
			!character_is_non_beginning && !previous_character_is_non_ending);
	}

	return can_line_break;
}

static bool utf32_is_east_asian_character(utf32 character)
{
	bool east_asian_character =
		(character.character >= 0x1100 && character.character <= 0x11FF) ||
		(character.character >= 0x3000 && character.character <= 0xD7AF) ||
		(character.character >= 0xF900 && character.character <= 0xFAFF) ||
		(character.character >= 0xFF00 && character.character <= 0xFFDC);

	return east_asian_character;
}

static bool utf32_is_non_beginning_character(utf32 character)
{
	bool result = false;

	switch (character.raw_character)
	{
	case '!':
	case '"':
	case '%':
	case ')':
	case ',':
	case '.':
	case ':':
	case ';':
	case '?':
	case ']':
	case '}':
	case 0x00B0:
	case 0x00B7:
	case 0x2013:
	case 0x2014:
	case 0x2019:
	case 0x201D:
	case 0x2022:
	case 0x2026:
	case 0x2027:
	case 0x2032:
	case 0x2033:
	case 0x2103:
	case 0x3001:
	case 0x3002:
	case 0x3009:
	case 0x300B:
	case 0x300D:
	case 0x300F:
	case 0x3011:
	case 0x3015:
	case 0x301E:
	case 0x3041:
	case 0x3043:
	case 0x3045:
	case 0x3047:
	case 0x3049:
	case 0x3063:
	case 0x3083:
	case 0x3085:
	case 0x3087:
	case 0x308E:
	case 0x30A1:
	case 0x30A3:
	case 0x30A5:
	case 0x30A7:
	case 0x30A9:
	case 0x30C3:
	case 0x30E3:
	case 0x30E5:
	case 0x30E7:
	case 0x30EE:
	case 0x30FC:
	case 0xFE30:
	case 0xFE50:
	case 0xFE51:
	case 0xFE52:
	case 0xFE54:
	case 0xFE55:
	case 0xFE56:
	case 0xFE57:
	case 0xFE5A:
	case 0xFE5C:
	case 0xFE5E:
	case 0xFF01:
	case 0xFF05:
	case 0xFF09:
	case 0xFF0C:
	case 0xFF0E:
	case 0xFF1A:
	case 0xFF1B:
	case 0xFF1F:
	case 0xFF3D:
	case 0xFF5D:
	case 0xFF61:
	case 0xFF64:
	case 0xFF70:
	case 0xFF9E:
	case 0xFF9F:
	case 0xFFE0:
		result = true;
		break;
	}

	return result;
}

static bool utf32_is_non_ending_character(utf32 character)
{
	bool result = false;

	switch (character.raw_character)
	{
	case '"':
	case '$':
	case '(':
	case '[':
	case '\\':
	case '{':
	case 0x2018:
	case 0x201C:
	case 0x2035:
	case 0x3008:
	case 0x300A:
	case 0x300C:
	case 0x300E:
	case 0x3010:
	case 0x3014:
	case 0x301D:
	case 0xFE59:
	case 0xFE5B:
	case 0xFE5D:
	case 0xFF04:
	case 0xFF08:
	case 0xFF3B:
	case 0xFF5B:
	case 0xFFE1:
	case 0xFFE5:
	case 0xFFE6:
		result = true;
		break;
	}

	return result;
}

bool is_private_use_character(wchar_t character)
{
	bool private_use_character = false;

	if (character >= k_first_unicode_private_use_character && character <= k_last_unicode_private_use_character)
	{
		private_use_character = true;
	}

	return private_use_character;
}

/* The name is a guess: the text from one of these characters to the next is drawn in the middle of the first one (see draw_string.cpp). */
bool utf32_is_key_icon(utf32 character)
{
	bool key_icon = false;

	key_icon = character.character >= _unicode_private_font_icon_first_key && character.character <= _unicode_private_font_icon_last_key;

	return key_icon;
}

/* Has every high surrogate its low one? */
bool wchar_string_is_valid_utf16(wchar_t const *string)
{
	bool valid = true;

	valid = valid && string;
	if (valid)
	{
		long count = wcslen(string);
		bool byte_swapped = string[0] == 0xFFFE;

		for (long index = 0; index < count; index++)
		{
			wchar_t character = string[index];

			if (byte_swapped)
			{
				character = (character >> 8) | ((character << 8) & 0xFF00);
			}

			if (character < k_first_high_surrogate || character > k_last_low_surrogate)
			{
				continue;
			}
			else if (character >= k_first_high_surrogate && character <= k_last_high_surrogate)
			{
				index++;
				if (index < count)
				{
					wchar_t low_surrogate = string[index];

					if (byte_swapped)
					{
						low_surrogate = (low_surrogate >> 8) | ((low_surrogate << 8) & 0xFF00);
					}

					if (low_surrogate < k_first_low_surrogate || low_surrogate > k_last_low_surrogate)
					{
						valid = false;
						break;
					}
				}
				else
				{
					valid = false;
					break;
				}
			}
			else
			{
				valid = false;
				break;
			}
		}
	}

	return valid;
}

bool wchar_string_has_special_character(wchar_t const *string)
{
	bool result = false;

	if (string)
	{
		long count = wcslen(string);
		bool byte_swapped = string[0] == 0xFFFE;

		for (long index = 0; index < count; index++)
		{
			wchar_t character = string[index];

			if (byte_swapped)
			{
				character = (character >> 8) | ((character << 8) & 0xFF00);
			}

			if (is_private_use_character(character))
			{
				result = true;
				break;
			}
			else if (uiscntrl(character))
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

void utf8_string_to_wchar_string(utf8 const *src, wchar_t *dst, long buffer_count)
{
	long src_index = 0;
	long buffer_index = 0;
	unsigned long const mask_high_1_bits = 0x80;
	unsigned long const mask_high_2_bits = 0xC0;
	unsigned long const mask_high_3_bits = 0xE0;
	unsigned long const mask_high_4_bits = 0xF0;
	unsigned long const mask_high_5_bits = 0xF8;

	while (src[src_index].character != 0)
	{
		bool valid = true;
		unsigned long character;
		unsigned long first_character = src[src_index].character;
		long encoding_size = 1;

		if ((first_character & mask_high_1_bits) == 0)
		{
			character = first_character;
			encoding_size = 1;
		}
		else if ((first_character & mask_high_3_bits) == mask_high_2_bits)
		{
			character = first_character & ~mask_high_3_bits;
			encoding_size = 2;
		}
		else if ((first_character & mask_high_4_bits) == mask_high_3_bits)
		{
			character = first_character & ~mask_high_4_bits;
			encoding_size = 3;
		}
		else if ((first_character & mask_high_5_bits) == mask_high_4_bits)
		{
			character = first_character & ~mask_high_5_bits;
			encoding_size = 4;
		}
		else
		{
			valid = false;
		}

		if (valid)
		{
			for (long pair_index = 1; valid && pair_index < encoding_size; pair_index++)
			{
				unsigned long current_character = src[src_index + pair_index].character;

				character <<= 6;
				character |= current_character & ~mask_high_2_bits;

				if ((current_character & mask_high_2_bits) != mask_high_1_bits)
				{
					valid = false;
				}
			}
		}

		if (valid)
		{
			src_index += encoding_size;
		}
		else
		{
			src_index++;
		}

		if (valid && buffer_index < buffer_count)
		{
			if (character <= UNSIGNED_LONG_MAX)
			{
				dst[buffer_index] = (wchar_t)character;
			}
			else
			{
				dst[buffer_index] = '?';
			}

			buffer_index++;
		}
	}

	if (buffer_index < buffer_count)
	{
		dst[buffer_index] = 0;
	}
	else if (buffer_index > 0)
	{
		match_assert(THIS_FILE, 4607, buffer_index == buffer_count);

		dst[buffer_index - 1] = 0;
	}
}

void wchar_string_to_utf8_string(wchar_t const *src, utf8 *dst, long buffer_count)
{
	long buffer_index = 0;

	for (long src_index = 0; src[src_index] != 0; src_index++)
	{
		e_utf32 character = (e_utf32)src[src_index];
		long count = 0;

		count = e_utf32_character_to_utf8_string(character, &dst[buffer_index], buffer_count - buffer_index);
		buffer_index += MIN(count, buffer_count - buffer_index);
	}

	if (buffer_index >= 0 && buffer_index < buffer_count)
	{
		dst[buffer_index].character = 0;
	}
	else if (buffer_index > 0)
	{
		match_assert(THIS_FILE, 4711, buffer_index == buffer_count);

		dst[buffer_index - 1].character = 0;
	}
}

static long e_utf32_character_to_utf8_string(e_utf32 utf32_character, utf8 *dst, long buffer_count)
{
	unsigned long character = utf32_character;
	long encoding_length = 0;
	unsigned long maximum_character_one_byte_encoding = 0x7F;
	unsigned long maximum_character_two_byte_encoding = 0x7FF;
	unsigned long maximum_character_three_byte_encoding = 0xFFFF;
	unsigned long maximum_character_four_byte_encoding = 0x1FFFFF;
	unsigned long first_character = 0;

	if (character <= maximum_character_one_byte_encoding)
	{
		first_character = character;
		encoding_length = 1;
	}
	else if (character <= maximum_character_two_byte_encoding)
	{
		first_character = character >> 6;
		first_character |= 0xC0;
		encoding_length = 2;
	}
	else if (character <= maximum_character_three_byte_encoding)
	{
		first_character = character >> 12;
		first_character |= 0xE0;
		encoding_length = 3;
	}
	else if (character <= maximum_character_four_byte_encoding)
	{
		first_character = character >> 18;
		first_character |= 0xF0;
		encoding_length = 4;
	}
	else
	{
		encoding_length = 0;
	}

	if (encoding_length > 0 && buffer_count > 0)
	{
		dst[0].character = (byte)first_character;
	}

	for (long dst_index = 1; dst_index < buffer_count && dst_index < encoding_length; dst_index++)
	{
		long shift = (encoding_length - dst_index - 1) * 6;

		dst[dst_index].character = (byte)(((character >> shift) & 0x3F) | 0x80);
	}

	return encoding_length;
}

/* The number of bytes, or NONE when `size` cuts a character */
long utf8_string_length(utf8 const *src, long size)
{
	long index = 0;

	while (index < size && src[index].character != 0)
	{
		if ((src[index].character & 0xF0) == 0xF0)
		{
			index += 4;
		}
		else if ((src[index].character & 0xE0) == 0xE0)
		{
			index += 3;
		}
		else if ((src[index].character & 0xC0) == 0xC0)
		{
			index += 2;
		}
		else
		{
			index++;
		}
	}

	if (index > size)
	{
		return NONE;
	}

	return index;
}

/* How many bytes the text needs as UTF-8 */
long wchar_string_utf8_size(wchar_t const *string, long count)
{
	unsigned long maximum_character_one_byte_encoding = 0x7F;
	unsigned long maximum_character_two_byte_encoding = 0x7FF;
	unsigned long maximum_character_three_byte_encoding = 0xFFFF;
	unsigned long maximum_character_four_byte_encoding = 0x1FFFFF;
	long size = 0;

	for (long index = 0; index < count && string[index] != 0; index++)
	{
		unsigned long character = string[index];

		if (character < maximum_character_one_byte_encoding)
		{
			size += 1;
		}
		else if (character < maximum_character_two_byte_encoding)
		{
			size += 2;
		}
		else if (character < maximum_character_three_byte_encoding)
		{
			size += 3;
		}
		else if (character < maximum_character_four_byte_encoding)
		{
			size += 4;
		}
		else
		{
			return NONE;
		}
	}

	return size;
}

/* ---------- c_utf8_string */

void c_utf8_string::set(char const *string, long count)
{
	reset();
	if (!string)
	{
		return;
	}

	if (count == 0)
	{
		m_count = 0;
		return;
	}

	m_count = count;
	if (count < 0)
	{
		m_count = csstrnlen(string, 4096) + 1;
	}

	if (!(m_string = new char[m_count]))
	{
		reset();
		return;
	}

	if (memcpy_s(m_string, m_count, string, PIN(count, 0, m_count)) != 0)
	{
		dispose();
	}
}

void c_utf8_string::reset()
{
	m_string = NULL;
	m_count = NONE;
}

void c_utf8_string::set(wchar_t const *string, long count)
{
	reset();
	if (!string)
	{
		return;
	}

	if (count < 0)
	{
		count = csstrnlen(string, 4096) + 1;
	}

	if (count == 0)
	{
		m_count = 0;
		return;
	}

	m_count = wchar_string_utf8_size(string, count) + 1;
	if (!(m_string = new char[m_count]))
	{
		reset();
		return;
	}

	wchar_string_to_utf8_string(string, (utf8 *)m_string, m_count);
	m_string[m_count - 1] = 0;
}

void c_utf8_string::dispose()
{
	if (m_string)
	{
		delete[] m_string;
	}
	reset();
}

/* ---------- c_wide_string */

void c_wide_string::set(char const *string, long count)
{
	reset();
	if (!string)
	{
		return;
	}

	/* the original tests the count, but does not use it */
	if (count < 0)
	{
		do {} while (0);
	}

	m_count = utf8_string_length((utf8 const *)string, 4096) + 1;
	if (m_count <= 0)
	{
		reset();
		return;
	}

	if (!(m_string = new wchar_t[m_count]))
	{
		reset();
		return;
	}

	utf8_string_to_wchar_string((utf8 const *)string, m_string, m_count);
	m_string[m_count - 1] = 0;
}

void c_wide_string::reset()
{
	m_string = NULL;
	m_count = NONE;
	m_ascii_string = NULL;
	m_ascii_count = NONE;
}

char const *c_wide_string::get_ascii()
{
	if (!m_string)
	{
		return "(null)";
	}

	m_ascii_count = m_count;
	if (!(m_ascii_string = new char[m_ascii_count]))
	{
		return "(null)";
	}

	wchar_string_to_ascii_string(m_string, m_ascii_string, m_ascii_count);
	m_ascii_string[m_ascii_count - 1] = 0;

	return m_ascii_string;
}

wchar_t const *c_wide_string::c_str()
{
	return m_string ? m_string : L"(null)";
}

void c_wide_string::dispose()
{
	if (m_string)
	{
		delete[] m_string;
	}
	if (m_ascii_string)
	{
		delete[] m_ascii_string;
	}
	reset();
}

/* ---------- c_text_file_buffer */

bool c_text_file_buffer::get_text(wchar_t **text, long *count)
{
	if (m_size <= 0)
	{
		return false;
	}

	*text = NULL;
	if (!m_data)
	{
		return false;
	}

	/* original bugs: a short is never equal to these numbers, and the mark of UTF-16 is 0xFEFF */
	short byte_order_mark = *(short *)m_data;
	if (byte_order_mark == 0xFFEE)
	{
		return convert_utf16((char *)m_data + 2, text, count);
	}
	else if (byte_order_mark == 0xEFBB && ((byte *)m_data)[2] == 0xBF)
	{
		return convert_utf8((char *)m_data + 3, text, count);
	}
	else
	{
		return convert_ascii((char *)m_data, text, count);
	}
}

bool c_text_file_buffer::convert_ascii(char const *string, wchar_t **text, long *count)
{
	*count = m_size;
	*text = (wchar_t *)debug_malloc(*count * sizeof(wchar_t), false, THIS_FILE, 0x133d, NULL, NULL, 0);
	if (!*text)
	{
		return false;
	}

	ascii_string_to_wchar_string(string, *text, *count);

	return true;
}

bool c_text_file_buffer::convert_utf8(char const *string, wchar_t **text, long *count)
{
	if (m_size < 0x40000)
	{
		*count = _mbstrnlen(string, m_size) + 1;
	}
	else
	{
		*count = m_size;
	}

	*text = (wchar_t *)debug_malloc(*count * sizeof(wchar_t), false, THIS_FILE, 0x134e, NULL, NULL, 0);
	if (!*text)
	{
		return false;
	}

	utf8_string_to_wchar_string((utf8 const *)string, *text, *count);

	return true;
}

bool c_text_file_buffer::convert_utf16(char const *string, wchar_t **text, long *count)
{
	*count = m_size >> 1;
	*text = (wchar_t *)debug_malloc(m_size, false, THIS_FILE, 0x135a, NULL, NULL, 0);
	csmemcpy(*text, string, m_size);

	return true;
}

template <typename t_character>
void string_to_utf32_string(t_character const *in_src, utf32 *in_dst,
	utf32 (*string_to_utf32_character)(t_character const *src, t_character const **out_next), long in_buffer_count)
{
	t_character const *src = in_src;
	utf32 *dst = in_dst;
	long buffer_count = in_buffer_count;

	while (buffer_count > 0)
	{
		if (buffer_count == 1)
		{
			dst->character = _unicode_end_of_string;
		}
		else
		{
			*dst = string_to_utf32_character(src, &src);
		}

		if (dst->character == _unicode_end_of_string)
		{
			break;
		}

		dst++;
		buffer_count--;
	}
}
