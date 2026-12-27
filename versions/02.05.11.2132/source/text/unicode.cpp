/* ---------- headers */

/* the functions of the library, not the inline versions of its headers */
#define _WCTYPE_INLINE_DEFINED

#include "cseries/cseries.h"
#include "text/unicode.h"
#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\text\\unicode.cpp"

/* ---------- macros */

/* A check that is compiled out; the statement it leaves is needed. */
#define check_destination_buffer(string) do {} while (0)

/* ---------- code */

wchar_t *ustrcpy(wchar_t *dest, wchar_t const *src)
{
	match_assert(THIS_FILE, 57, dest != NULL);
	match_assert(THIS_FILE, 58, src != NULL);

	wchar_t *result = wcscpy(dest, src);

	return result;
}

wchar_t *ustrcat(wchar_t *dest, wchar_t const *src)
{
	match_assert(THIS_FILE, 79, dest != NULL);
	match_assert(THIS_FILE, 80, src != NULL);
	check_destination_buffer(dest);

	wchar_t *result = wcscat(dest, src);

	return result;
}

int ustrcmp(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 107, string1 != NULL);
	match_assert(THIS_FILE, 108, string2 != NULL);

	int result = wcscmp(string1, string2);

	return result;
}

unsigned int ustrlen(wchar_t const *string)
{
	match_assert(THIS_FILE, 149, string != NULL);

	unsigned int size = wcslen(string);

	return size;
}

unsigned int ustrnlen(wchar_t const *string, unsigned int count)
{
	unsigned int size;

	match_assert(THIS_FILE, 166, string != NULL);

	for (size = 0; size < count && string[size] != 0; size++)
	{
	}

	return size;
}

wchar_t *ustrchr(wchar_t const *string, wchar_t c)
{
	wchar_t *result = wcschr(string, c);

	return result;
}

int ustrcoll(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 203, string1 != NULL);
	match_assert(THIS_FILE, 204, string2 != NULL);

	int result = wcscoll(string1, string2);

	return result;
}

unsigned int ustrcspn(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 221, string != NULL);
	match_assert(THIS_FILE, 222, character_set != NULL);

	unsigned int result = wcscspn(string, character_set);

	return result;
}

wchar_t *ustrncat(wchar_t *dest, wchar_t const *src, unsigned int count)
{
	match_assert(THIS_FILE, 256, dest != NULL);
	match_assert(THIS_FILE, 257, src != NULL);
	check_destination_buffer(dest);

	wchar_t *result = wcsncat(dest, src, count);

	return result;
}

int ustrncmp(wchar_t const *string1, wchar_t const *string2, unsigned int count)
{
	match_assert(THIS_FILE, 294, string1 != NULL);
	match_assert(THIS_FILE, 295, string2 != NULL);

	int result = wcsncmp(string1, string2, count);

	return result;
}

wchar_t *ustrncpy(wchar_t *dest, wchar_t const *src, unsigned int count)
{
	match_assert(THIS_FILE, 342, dest != NULL);
	match_assert(THIS_FILE, 343, src != NULL);

	wchar_t *result = wcsncpy(dest, src, count);

	return result;
}

wchar_t *ustrnzcpy(wchar_t *dest, wchar_t const *src, unsigned int count)
{
	match_assert(THIS_FILE, 369, dest != NULL);
	match_assert(THIS_FILE, 370, src != NULL);
	match_assert(THIS_FILE, 371, count > 0);

	wchar_t *result = ustrncpy(dest, src, count - 1);
	dest[count - 1] = 0;

	return result;
}

wchar_t *ustrpbrk(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 385, string != NULL);
	match_assert(THIS_FILE, 386, character_set != NULL);

	wchar_t *result = wcspbrk(string, character_set);

	return result;
}

wchar_t *ustrrchr(wchar_t const *string, wchar_t c)
{
	match_assert(THIS_FILE, 420, string != NULL);

	wchar_t *result = wcsrchr(string, c);

	return result;
}

unsigned int ustrspn(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 444, string != NULL);
	match_assert(THIS_FILE, 445, character_set != NULL);

	unsigned int result = wcsspn(string, character_set);

	return result;
}

wchar_t *ustrstr(wchar_t const *string, wchar_t const *character_set)
{
	match_assert(THIS_FILE, 478, string != NULL);
	match_assert(THIS_FILE, 479, character_set != NULL);

	wchar_t *result = wcsstr(string, character_set);

	return result;
}

wchar_t *ustrtok(wchar_t *string, wchar_t const *delimiters)
{
	match_assert(THIS_FILE, 515, delimiters != NULL);

	wchar_t *result = wcstok(string, delimiters);

	return result;
}

unsigned int ustrxfrm(wchar_t *dest, wchar_t const *src, unsigned int count)
{
	match_assert(THIS_FILE, 562, dest != NULL);
	match_assert(THIS_FILE, 563, src != NULL);

	unsigned int result = wcsxfrm(dest, src, count);

	return result;
}

wchar_t *ustrlwr(wchar_t *string)
{
	match_assert(THIS_FILE, 580, string != NULL);

	wchar_t *result = _wcslwr(string);

	return result;
}

wchar_t *ustrupr(wchar_t *string)
{
	match_assert(THIS_FILE, 601, string != NULL);

	wchar_t *result = _wcsupr(string);

	return result;
}

wchar_t *ustrnlwr(wchar_t *string, unsigned int count)
{
	wchar_t *p;

	match_assert(THIS_FILE, 623, string != NULL);

	for (p = string; *p != 0 && count >= 0; p++)
	{
		*p = utolower(*p);
		count--;
	}

	return string;
}

wchar_t *ustrnupr(wchar_t *string, unsigned int count)
{
	wchar_t *p;

	match_assert(THIS_FILE, 640, string != NULL);

	for (p = string; *p != 0 && count >= 0; p++)
	{
		*p = utoupper(*p);
		count--;
	}

	return string;
}

int ustricmp(wchar_t const *string1, wchar_t const *string2)
{
	match_assert(THIS_FILE, 657, string1 != NULL);
	match_assert(THIS_FILE, 658, string2 != NULL);

	int result = _wcsicmp(string1, string2);

	return result;
}

int ustrnicmp(wchar_t const *string1, wchar_t const *string2, unsigned int count)
{
	match_assert(THIS_FILE, 704, string1 != NULL);
	match_assert(THIS_FILE, 705, string2 != NULL);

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

int utoupper(wchar_t c)
{
	return towupper(c);
}

int utolower(wchar_t c)
{
	return towlower(c);
}

wchar_t ufgetc(FILE *stream)
{
	match_assert(THIS_FILE, 883, stream != NULL);

	return fgetwc(stream);
}

wchar_t ufputc(wchar_t c, FILE *stream)
{
	match_assert(THIS_FILE, 895, stream != NULL);

	return fputwc(c, stream);
}

wchar_t uungetc(wchar_t c, FILE *stream)
{
	match_assert(THIS_FILE, 907, stream != NULL);

	return ungetwc(c, stream);
}

wchar_t *ufgets(wchar_t *string, int size, FILE *stream)
{
	match_assert(THIS_FILE, 920, string != NULL);

	return fgetws(string, size, stream);
}

int ufputs(wchar_t const *string, FILE *stream)
{
	match_assert(THIS_FILE, 933, string != NULL);

	return fputws(string, stream);
}

wchar_t *ugets(wchar_t *string)
{
	match_assert(THIS_FILE, 945, string != NULL);
	check_destination_buffer(string);

	return _getws(string);
}

int uputs(wchar_t const *string)
{
	match_assert(THIS_FILE, 959, string != NULL);

	return _putws(string);
}

int ufprintf(FILE *stream, wchar_t const *format, ...)
{
	va_list ap;
	int result;

	match_assert(THIS_FILE, 974, stream != NULL);
	match_assert(THIS_FILE, 975, format != NULL);

	va_start(ap, format);
	result = vfwprintf(stream, format, ap);
	va_end(ap);

	return result;
}

int uprintf(wchar_t const *format, ...)
{
	va_list ap;
	int result;

	match_assert(THIS_FILE, 997, format != NULL);

	va_start(ap, format);
	result = vwprintf(format, ap);
	va_end(ap);

	return result;
}

int usprintf(wchar_t *string, wchar_t const *format, ...)
{
	va_list ap;
	int result;

	match_assert(THIS_FILE, 1020, string != NULL);
	match_assert(THIS_FILE, 1021, format != NULL);
	check_destination_buffer(string);
	check_destination_buffer(string);

	va_start(ap, format);
	result = vswprintf(string, format, ap);
	va_end(ap);

	return result;
}

int usnprintf(wchar_t *string, unsigned int size, wchar_t const *format, ...)
{
	va_list ap;
	int result;

	match_assert(THIS_FILE, 1050, string != NULL);
	check_destination_buffer(string);

	va_start(ap, format);
	result = _vsnwprintf(string, size, format, ap);
	va_end(ap);

	return result;
}

int usnzprintf(wchar_t *string, unsigned int size, wchar_t const *format, ...)
{
	va_list ap;
	int result;

	match_assert(THIS_FILE, 1077, string != NULL);
	match_assert(THIS_FILE, 1078, size > 0);
	check_destination_buffer(string);

	va_start(ap, format);
	result = _vsnwprintf(string, size - 1, format, ap);
	va_end(ap);
	string[size - 1] = 0;

	return result;
}

int uvfprintf(FILE *stream, wchar_t const *format, va_list args)
{
	match_assert(THIS_FILE, 1104, stream != NULL);
	match_assert(THIS_FILE, 1105, format != NULL);

	return vfwprintf(stream, format, args);
}

int uvprintf(wchar_t const *format, va_list args)
{
	match_assert(THIS_FILE, 1118, format != NULL);

	return vwprintf(format, args);
}

int uvsnprintf(wchar_t *string, unsigned int size, wchar_t const *format, va_list args)
{
	match_assert(THIS_FILE, 1132, string && format);
	check_destination_buffer(string);

	return _vsnwprintf(string, size, format, args);
}

int uvsprintf(wchar_t *string, wchar_t const *format, va_list args)
{
	match_assert(THIS_FILE, 1148, string != NULL);
	match_assert(THIS_FILE, 1149, format != NULL);
	check_destination_buffer(string);
	check_destination_buffer(string);

	return vswprintf(string, format, args);
}

FILE *ufdopen(int fd, wchar_t const *path)
{
	match_assert(THIS_FILE, 1193, path != NULL);

	return _wfdopen(fd, path);
}

FILE *ufopen(wchar_t const *path, wchar_t const *mode)
{
	match_assert(THIS_FILE, 1205, path != NULL);
	match_assert(THIS_FILE, 1206, mode != NULL);

	return _wfopen(path, mode);
}

int ufclose(FILE *stream)
{
	match_assert(THIS_FILE, 1217, stream != NULL);

	return fclose(stream);
}

FILE *ufreopen(wchar_t const *path, wchar_t const *mode, FILE *stream)
{
	match_assert(THIS_FILE, 1227, path != NULL);
	match_assert(THIS_FILE, 1228, mode != NULL);

	return _wfreopen(path, mode, stream);
}

void uperror(wchar_t const *string)
{
	match_assert(THIS_FILE, 1239, string != NULL);

	_wperror(string);
}

FILE *upopen(wchar_t const *command, wchar_t const *mode)
{
	match_assert(THIS_FILE, 1250, command != NULL);
	match_assert(THIS_FILE, 1251, mode != NULL);

#ifdef _XBOX
	return NULL;
#else
	return _wpopen(command, mode);
#endif // _XBOX
}

int uremove(wchar_t const *path)
{
	match_assert(THIS_FILE, 1267, path != NULL);

	return _wremove(path);
}

wchar_t *utmpnam(wchar_t *string)
{
	return _wtmpnam(string);
}

long ustrtol(wchar_t const *nptr, wchar_t **endptr, int base)
{
	match_assert(THIS_FILE, 1291, nptr != NULL);

	return wcstol(nptr, endptr, base);
}

unsigned long ustrtoul(wchar_t const *nptr, wchar_t **endptr, int base)
{
	match_assert(THIS_FILE, 1309, nptr != NULL);

	return wcstoul(nptr, endptr, base);
}

double ustrtod(wchar_t const *nptr, wchar_t **endptr)
{
	match_assert(THIS_FILE, 1326, nptr != NULL);

	return wcstod(nptr, endptr);
}

int uatoi(wchar_t const *string)
{
	match_assert(THIS_FILE, 1344, string != NULL);

	return _wtoi(string);
}

char *wide_to_ascii(wchar_t const *unicode, char *ascii, unsigned int ascii_length)
{
	match_assert(THIS_FILE, 1363, unicode && ascii);

	int length = ustrlen(unicode);

	if (length > ascii_length - 1)
	{
		ascii = NULL;
	}
	else
	{
		bool valid = true;
		int index;

		for (index = 0; index < length; index++)
		{
			if (unicode[index] & 0xFF80)
			{
				valid = false;
				break;
			}
		}

		if (valid)
		{
			for (index = 0; index < length; index++)
			{
				ascii[index] = (char)unicode[index];
			}

			ascii[index] = '\0';
		}
		else
		{
			ascii = NULL;
		}
	}

	return ascii;
}

wchar_t *ascii_to_wide(char const *ascii, wchar_t *unicode, unsigned int unicode_length)
{
	match_assert(THIS_FILE, 1408, ascii && unicode);

	int length = strlen(ascii);

	if (unicode_length >= (length + 1) * sizeof(wchar_t))
	{
		int index;

		unicode[length] = 0;

		for (index = length - 1; index >= 0; index--)
		{
			unicode[index] = ascii[index];
		}
	}
	else
	{
		unicode = NULL;
	}

	return unicode;
}
