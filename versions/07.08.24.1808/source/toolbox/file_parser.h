#ifndef __FILE_PARSER_H__
#define __FILE_PARSER_H__
#pragma once

/* ---------- constants */

enum
{
	MAXIMUM_FILE_PARSER_NUMBER_LENGTH = 32
};

/* ---------- classes */

/* Reads the fields of a text file, line by line. The file has to be in memory and ends with a zero; the parser writes to it. */
class file_parser
{
public:
	file_parser(char *file_data, unsigned long file_size, char const *line_delimiters);

	/* the first character of what is left of the line; only the input settings use it */
	char get_first_character(void) const;

	bool try_to_advance_line(void);
	void advance_line(void);
	void get_string(char *string, short maximum_length, char delimiter);
	void get_tag(unsigned long *tag, char delimiter);
	void get_char_integer(char *value, char delimiter);
	void get_short_integer(short *value, char delimiter);
	void get_long_integer(long *value, char delimiter);
	void get_real(real *value, char delimiter);

	bool at_end_of_line(void) const
	{
		return end_of_line;
	}

	/* after an error the parser reads no more lines */
	bool has_error(void) const
	{
		return error;
	}

	void set_error(void)
	{
		error = true;
	}

	/* whether the file has the fields of the current version of its tag group, in their order */
	bool is_current_version(void) const
	{
		return current_version;
	}

	void set_current_version(bool current)
	{
		current_version = current;
	}

	virtual void verify_tag(char *string);
	virtual void verify_char_integer(char *string);
	virtual void verify_short_integer(char *string);
	virtual void verify_long_integer(char *string);
	virtual void verify_real(char *string);

public:
	bool error;
	bool current_version;
	bool end_of_line;
	char *data;
	char *data_start;
	unsigned long data_size;
	char *line;
	char const *line_delimiters;
};

/* Remembers whether the last number was one. */
class validating_file_parser : public file_parser
{
public:
	validating_file_parser(char *file_data, unsigned long file_size, char const *line_delimiters);

	bool last_field_valid(void) const
	{
		return valid;
	}

protected:
	virtual void verify_tag(char *string);
	virtual void verify_char_integer(char *string);
	virtual void verify_short_integer(char *string);
	virtual void verify_long_integer(char *string);
	virtual void verify_real(char *string);

public:
	bool valid;
};

/* Throws an exception for a number that is none. */
class safe_file_parser : public file_parser
{
public:
	safe_file_parser(char *file_data, unsigned long file_size, char const *line_delimiters);

protected:
	virtual void verify_tag(char *string);
	virtual void verify_char_integer(char *string);
	virtual void verify_short_integer(char *string);
	virtual void verify_long_integer(char *string);
	virtual void verify_real(char *string);
};

#endif // __FILE_PARSER_H__
