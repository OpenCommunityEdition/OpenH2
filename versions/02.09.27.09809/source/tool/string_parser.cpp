/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/string_parser.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\string_parser.cpp"

/* ---------- globals */

char const *c_string_parser::k_default_token_delimiters = "\n\r\t";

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
	char parsed_string[32];

	match_assert(THIS_FILE, 42, parse_success);
	match_assert(THIS_FILE, 43, result);

	parse_success = parse_success && get_string(parsed_string, sizeof(parsed_string));
	if (parse_success)
	{
		*result = atoi(parsed_string);
	}

	return parse_success;
}

bool c_string_parser::get_real(real *result)
{
	char parsed_string[32];

	match_assert(THIS_FILE, 60, parse_success);
	match_assert(THIS_FILE, 61, result);

	parse_success = parse_success && get_string(parsed_string, sizeof(parsed_string));
	if (parse_success)
	{
		*result = (real)atof(parsed_string);
	}

	return parse_success;
}

void c_string_parser::set_text(char *new_text)
{
	match_assert(THIS_FILE, 77, parse_success);
	text = new_text;
}

void c_string_parser::set_token_delimiters(char const *delimiters)
{
	csstrnzcpy(token_delimiters, "", sizeof(token_delimiters));
	csstrnzcat(token_delimiters, delimiters, sizeof(token_delimiters));
}

bool c_string_parser::get_string(char *result, long length)
{
	match_assert(THIS_FILE, 91, result);
	match_assert(THIS_FILE, 92, length>=0);

	char *token = NULL;

	if (parse_success && text)
	{
		do
		{
			char *token_end = strpbrk(text, "\n\r");
			char *character = text;

			token = text;
			text = NULL;
			while (character != token_end && *character && !isgraph(*character))
			{
				character++;
				token++;
			}

			if (*character != ';' && *character != '/' && *character != '}' && *character != '{' && character != token_end)
			{
				char *new_token_end = strpbrk(token, token_delimiters);

				if (new_token_end)
				{
					match_assert(THIS_FILE, 135, !new_token_end || new_token_end<=token_end);
					*new_token_end++ = '\0';
					text = new_token_end + strspn(new_token_end, token_delimiters);
				}

				break;
			}

			if (token_end)
			{
				text = token_end + strspn(token_end, "\n\r");
			}
		} while (token);
	}

	if (token)
	{
		csstrnzcpy(result, token, length);
		csstrnlwr(result, length);

		bool found_end = false;

		for (long index = strlen(result) - 1; index >= 0; index--)
		{
			if (!isprint(result[index]))
			{
				result[index] = '_';
			}

			if (isspace(result[index]))
			{
				if (!found_end)
				{
					result[index] = '\0';
				}
			}
			else
			{
				found_end = true;
			}
		}

		if (!strlen(result))
		{
			csstrnzcpy(result, "<empty string>", length);
		}
	}
	else
	{
		csnzprintf(error, sizeof(error), "unexpected end of file during parse");
		parse_success = false;
	}

	return parse_success;
}
