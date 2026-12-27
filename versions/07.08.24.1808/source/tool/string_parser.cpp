/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/string_parser.h"

#include <ctype.h>
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\string_parser.cpp"

/* ---------- globals */

wchar_t const *c_string_parser::k_default_token_delimiters = L"\n\r\t";

/* ---------- code */

bool c_string_parser::get_count(char const *type_string, long *result)
{
	match_assert(THIS_FILE, 19, parse_success);
	match_assert(THIS_FILE, 20, type_string);
	match_assert(THIS_FILE, 21, result);

	parse_success = parse_success && get_long(result);
	if (parse_success && *result < 0)
	{
		csnzprintf(error, sizeof(error), "invalid %s count %d", type_string, *result);
		parse_success = false;
	}

	return parse_success;
}

bool c_string_parser::get_long(long *result)
{
	wchar_t parsed_string[32];

	match_assert(THIS_FILE, 42, parse_success);
	match_assert(THIS_FILE, 43, result);

	parse_success = parse_success && get_string(parsed_string, NUMBEROF(parsed_string));
	if (parse_success)
	{
		*result = _wtoi(parsed_string);
	}

	return parse_success;
}

bool c_string_parser::get_real(real *result)
{
	wchar_t parsed_string[32];

	match_assert(THIS_FILE, 60, parse_success);
	match_assert(THIS_FILE, 61, result);

	parse_success = parse_success && get_string(parsed_string, NUMBEROF(parsed_string));
	if (parse_success)
	{
		__try
		{
			*result = (real)_wtof(parsed_string);
		}
		__except (GetExceptionCode() >= EXCEPTION_FLT_DENORMAL_OPERAND && GetExceptionCode() <= EXCEPTION_FLT_UNDERFLOW ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
		{
			_clearfp();
			*result = 0.f;
			parse_success = false;
			csnzprintf(error, sizeof(error), "invalid float");
		}
	}

	return parse_success;
}

void c_string_parser::set_text(wchar_t *new_text)
{
	match_assert(THIS_FILE, 89, parse_success);
	text = new_text;
}

bool c_string_parser::get_string(wchar_t *result, long length)
{
	wchar_t *token = NULL;
	bool skip_line;

	match_assert(THIS_FILE, 103, result);
	match_assert(THIS_FILE, 104, length>=0);

	if (parse_success && text)
	{
		do
		{
			if (!text)
			{
				parse_success = false;
				token = NULL;
				break;
			}

			wchar_t *token_end = (wchar_t *)wcspbrk((wchar_t const *)text, L"\n\r");
			wchar_t *character = text;

			token = text;
			text = NULL;
			skip_line = false;
			while (character != token_end && *character && !iswgraph(*character))
			{
				character++;
				token++;
			}

			if (*character == L';' || *character == L'/' || *character == L'}' || *character == L'{' || character == token_end)
			{
				skip_line = true;
				if (token_end)
				{
					text = token_end + wcsspn(token_end, L"\n\r");
				}
			}
			else
			{
				wchar_t *new_token_end = (wchar_t *)wcspbrk((wchar_t const *)token, token_delimiters);

				match_assert(THIS_FILE, 153, !new_token_end || new_token_end<=token_end);
				if (new_token_end)
				{
					*new_token_end++ = L'\0';
					text = new_token_end + wcsspn(new_token_end, token_delimiters);
				}
			}
		} while (skip_line && token);
	}

	if (token)
	{
		csstrnzcpy(result, token, length);
		_wcslwr_s(result, length);

		bool found_end = false;

		for (long index = wcslen(result) - 1; index >= 0; index--)
		{
			if (!iswprint(result[index]))
			{
				result[index] = L'_';
			}

			if (iswspace(result[index]))
			{
				if (!found_end)
				{
					result[index] = L'\0';
				}
			}
			else
			{
				found_end = true;
			}
		}

		if (!wcslen(result))
		{
			csstrnzcpy(result, L"<empty string>", length);
		}
	}
	else
	{
		csnzprintf(error, sizeof(error), "unexpected end of file during parse");
		parse_success = false;
	}

	return parse_success;
}

wchar_t const *c_string_parser::get_token_delimiters(void) const
{
	return token_delimiters;
}

void c_string_parser::set_token_delimiters(wchar_t const *delimiters)
{
	csstrnzcpy(token_delimiters, L"", NUMBEROF(token_delimiters));
	append_token_delimiters(delimiters);
}

void c_string_parser::append_token_delimiters(wchar_t const *delimiters)
{
	csstrnzcat(token_delimiters, delimiters, NUMBEROF(token_delimiters));
}
