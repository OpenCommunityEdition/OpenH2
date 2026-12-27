#ifndef __STRING_PARSER_H__
#define __STRING_PARSER_H__
#pragma once

/* ---------- constants */

enum
{
	k_string_parser_maximum_delimiters = 32,
	k_string_parser_error_length = 512
};

/* ---------- classes */

/* Cuts a text into its tokens; everything behind ; / { or } up to the end of the line is a comment. */
class c_string_parser
{
public:
	c_string_parser(void) :
		text(NULL),
		parse_success(true)
	{
		set_token_delimiters(k_default_token_delimiters);
	}

	void set_token_delimiters(char const *delimiters);
	void set_text(char *new_text);

	bool get_count(char const *type_string, long *result);
	bool get_long(long *result);
	bool get_real(real *result);
	bool get_string(char *result, long length);

	static char const *k_default_token_delimiters;

	char *text;
	char token_delimiters[k_string_parser_maximum_delimiters + 1];
	bool parse_success;
	char error[k_string_parser_error_length + 1];
};

#endif // __STRING_PARSER_H__
