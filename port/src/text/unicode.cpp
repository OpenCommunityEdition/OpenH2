/* ---------- headers */

#include "cseries/cseries.h"
#include "text/unicode.h"

#include "unicode.inc"

static_assert(sizeof(wchar_t) == 2);

/* Linux libc takes 32-bit wchar_t. Keep sep27's counts in 16-bit units,
   including the padding that wcsncpy writes into fixed-size records. */
unsigned int ustrlen(wchar_t const *string)
{
	wchar_t const *end = string;
	while (*end)
		end++;
	return end - string;
}

wchar_t *ustrncpy(wchar_t *dest, wchar_t const *src, long count)
{
	for (long i = 0; i < count; i++)
	{
		dest[i] = *src;
		if (*src)
			src++;
	}
	return dest;
}

int ustrncmp(wchar_t const *left, wchar_t const *right, long count)
{
	for (long i = 0; i < count; i++)
		if (!left[i] || left[i] != right[i])
			return left[i] - right[i];
	return 0;
}

/* _wcsicmp in the C locale folds only ASCII. */
static int lowercase(wchar_t c)
{
	return c >= L'A' && c <= L'Z' ? c + (L'a' - L'A') : c;
}

int ustricmp(wchar_t const *string1, wchar_t const *string2)
{
	while (*string1 && lowercase(*string1) == lowercase(*string2))
	{
		string1++;
		string2++;
	}
	return lowercase(*string1) - lowercase(*string2);
}
