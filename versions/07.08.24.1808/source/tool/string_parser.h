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

	~c_string_parser(void)
	{
	}

	void set_token_delimiters(wchar_t const *delimiters);
	void append_token_delimiters(wchar_t const *delimiters);
	wchar_t const *get_token_delimiters(void) const;
	void set_text(wchar_t *new_text);

	bool get_count(char const *type_string, long *result);
	bool get_long(long *result);
	bool get_real(real *result);
	bool get_string(wchar_t *result, long length);

	char const *get_error(void) const
	{
		return error;
	}

	static wchar_t const *k_default_token_delimiters;

	wchar_t *text;
	wchar_t token_delimiters[k_string_parser_maximum_delimiters + 1];
	bool parse_success;
	char error[k_string_parser_error_length + 1];
};

#endif // __STRING_PARSER_H__
