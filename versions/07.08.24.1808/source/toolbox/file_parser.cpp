/* ---------- headers */

#include "cseries/cseries.h"
#include "toolbox/file_parser.h"

#include <ctype.h>
#include <exception>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\toolbox\\file_parser.cpp"

/* ---------- code */

file_parser::file_parser(char *file_data, unsigned long file_size, char const *line_delimiters) :
	line_delimiters(line_delimiters)
{
	data = file_data;
	data_start = file_data;
	data_size = file_size;
	line = NULL;
	error = false;
	current_version = false;
	end_of_line = false;
}

char file_parser::get_first_character(void) const
{
	return *line;
}

void file_parser::advance_line(void)
{
	error |= !try_to_advance_line();
}

bool file_parser::try_to_advance_line(void)
{
	match_assert(THIS_FILE, 40, data);

	line = NULL;
	end_of_line = false;

	if (!error)
	{
		while ((unsigned long)(data - data_start) < data_size && isspace((unsigned char)*data))
		{
			data++;
		}

		if ((unsigned long)(data - data_start) >= data_size)
		{
			error = true;
		}
		else if (*data)
		{
			line = data;

			while (*data && !strchr(line_delimiters, *data))
			{
				data++;
			}

			if (*data)
			{
				*data = 0;
				data++;

				while (*data && strchr(line_delimiters, *data))
				{
					data++;
				}
			}
		}
	}

	return line != NULL;
}

void file_parser::get_tag(unsigned long *tag, char delimiter)
{
	char parsed_string[MAXIMUM_FILE_PARSER_NUMBER_LENGTH];

	get_string(parsed_string, MAXIMUM_FILE_PARSER_NUMBER_LENGTH, delimiter);
	verify_tag(parsed_string);
	*tag = string_to_tag(parsed_string);

	if (*tag == 0)
	{
		*tag = NONE;
	}
}

void file_parser::get_char_integer(char *value, char delimiter)
{
	char parsed_string[MAXIMUM_FILE_PARSER_NUMBER_LENGTH];

	get_string(parsed_string, MAXIMUM_FILE_PARSER_NUMBER_LENGTH, delimiter);
	verify_char_integer(parsed_string);
	*value = (char)atoi(parsed_string);
}

void file_parser::get_short_integer(short *value, char delimiter)
{
	char parsed_string[MAXIMUM_FILE_PARSER_NUMBER_LENGTH];

	get_string(parsed_string, MAXIMUM_FILE_PARSER_NUMBER_LENGTH, delimiter);
	verify_short_integer(parsed_string);
	*value = (short)atoi(parsed_string);
}

void file_parser::get_long_integer(long *value, char delimiter)
{
	char parsed_string[MAXIMUM_FILE_PARSER_NUMBER_LENGTH];

	get_string(parsed_string, MAXIMUM_FILE_PARSER_NUMBER_LENGTH, delimiter);
	verify_long_integer(parsed_string);
	*value = (long)atoi(parsed_string);
}

void file_parser::get_real(real *value, char delimiter)
{
	char parsed_string[MAXIMUM_FILE_PARSER_NUMBER_LENGTH];

	get_string(parsed_string, MAXIMUM_FILE_PARSER_NUMBER_LENGTH, delimiter);
	verify_real(parsed_string);
	*value = (real)atof(parsed_string);
}

void file_parser::get_string(char *string, short maximum_length, char delimiter)
{
	if (line)
	{
		char *end = strchr(line, delimiter);

		if (end)
		{
			*end = 0;
		}

		csstrnzcpy(string, line, maximum_length);

		if (end)
		{
			end_of_line = false;
			line = end + 1;
		}
		else
		{
			end_of_line = true;
			line += strlen(line);
		}
	}
	else
	{
		csstrnzcpy(string, "", maximum_length);
	}
}

void file_parser::verify_tag(char *string)
{
}

void file_parser::verify_char_integer(char *string)
{
}

void file_parser::verify_short_integer(char *string)
{
}

void file_parser::verify_long_integer(char *string)
{
}

void file_parser::verify_real(char *string)
{
}

safe_file_parser::safe_file_parser(char *file_data, unsigned long file_size, char const *line_delimiters) :
	file_parser(file_data, file_size, line_delimiters)
{
}

void safe_file_parser::verify_tag(char *string)
{
	/* the condition is gone, every string is a tag */
	if (false)
	{
		throw std::exception("invalid tag string");
	}
}

void safe_file_parser::verify_char_integer(char *string)
{
	char *end_data;
	long length = strlen(string);
	long value = strtol(string, &end_data, 10);

	if (!length || end_data - string < length || value < CHAR_MIN || value > CHAR_MAX)
	{
		throw std::exception("invalid char integer string");
	}
}

void safe_file_parser::verify_short_integer(char *string)
{
	char *end_data;
	long length = strlen(string);
	long value = strtol(string, &end_data, 10);

	if (!length || end_data - string < length || value < SHRT_MIN || value > SHRT_MAX)
	{
		throw std::exception("invalid short integer string");
	}
}

void safe_file_parser::verify_long_integer(char *string)
{
	char *end_data;
	long length = strlen(string);

	strtol(string, &end_data, 10);

	if (!length || end_data - string < length)
	{
		throw std::exception("invalid long integer string");
	}
}

void safe_file_parser::verify_real(char *string)
{
	char *end_data;
	long length = strlen(string);

	strtod(string, &end_data);

	if (!length || end_data - string < length)
	{
		throw std::exception("invalid real number string");
	}
}

validating_file_parser::validating_file_parser(char *file_data, unsigned long file_size, char const *line_delimiters) :
	file_parser(file_data, file_size, line_delimiters)
{
}

void validating_file_parser::verify_tag(char *string)
{
	valid = true;
}

void validating_file_parser::verify_char_integer(char *string)
{
	char *end_data;
	long length = strlen(string);
	long value = strtol(string, &end_data, 10);

	valid = length && end_data - string >= length && value >= CHAR_MIN && value <= CHAR_MAX;
}

void validating_file_parser::verify_short_integer(char *string)
{
	char *end_data;
	long length = strlen(string);
	long value = strtol(string, &end_data, 10);

	valid = length && end_data - string >= length && value >= SHRT_MIN && value <= SHRT_MAX;
}

void validating_file_parser::verify_long_integer(char *string)
{
	char *end_data;
	long length = strlen(string);

	strtol(string, &end_data, 10);
	valid = length && end_data - string >= length;
}

void validating_file_parser::verify_real(char *string)
{
	char *end_data;
	long length = strlen(string);

	strtod(string, &end_data);
	valid = length && end_data - string >= length;
}
