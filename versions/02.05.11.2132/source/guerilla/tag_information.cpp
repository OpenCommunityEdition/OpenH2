/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "editor/editor_stubs.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_utilities.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "toolbox/file_parser.h"
#include "toolbox/tag_helpers.h"
#include "tool/tag_block_format_element.h"
#include "tool/tags_interface.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

/* __FILE__ in the original: sapien's project named this file by its path, guerilla's by its bare name */
#ifdef SAPIEN_BUILD
#define THIS_FILE "\\prophets\\source\\guerilla\\tag_information.cpp"
#else
#define THIS_FILE "tag_information.cpp"
#endif

#define FIELD_DELIMITER '\t'
#define VALUE_DELIMITER ','

#define BEGIN_ELEMENT_STRING_LENGTH 8
#define END_ELEMENT_STRING_LENGTH 12

#define DEGREES_TO_RADIANS 0.017453292f

enum
{
	MAXIMUM_TEXT_NAME_LENGTH = 31,
	MAXIMUM_TEXT_STRING_LENGTH = 255
};

/* ---------- globals */

static char const *field_type_names[NUMBER_OF_TAG_FIELD_TYPES] =
{
	"string",
	"long string",
	"string id",
	"old string id",
	"char integer",
	"short integer",
	"long integer",
	"angle",
	"tag",
	"enum",
	"long flags",
	"word flags",
	"byte flags",
	"point 2d",
	"rectangle 2d",
	"rgb color",
	"argb color",
	"real",
	"real fraction",
	"real point 2d",
	"real point 3d",
	"real vector 2d",
	"real vector 3d",
	"real quaternion",
	"real euler angles 2d",
	"real euler angles 3d",
	"real plane 2d",
	"real plane 3d",
	"real rgb color",
	"real argb color",
	"real hsv color",
	"real ahsv color",
	"short integer bounds",
	"angle bounds",
	"real bounds",
	"fraction bounds",
	"tag reference",
	"block",
	"short block index",
	"short block index",
	"long block index",
	"long block index",
	"data",
	"vertex buffer",
	"array start",
	"array end",
	"pad",
	"useless pad",
	"skip",
	"explanation",
	"custom",
	"struct",
	"terminator X"
};

char const *block_information::begin_element_string = "element ";
char const *block_information::end_element_string = "end element ";

/* ---------- code */

field_information::field_information(block_information *parent_field, tag_field const *field, long offset, long size, void *address, tag_information *tag_info)
{
	this->field = field;
	this->address = address;
	this->tag_info = tag_info;
	this->dialog = NULL;
	this->next_field = NULL;
	this->parent_field = parent_field;
	this->offset = offset;
	this->size = size;
}

field_information::~field_information()
{
}

unsigned long field_information::get_field_render_flags(void *, void *) const
{
	return 0;
}

long field_information::get_indent() const
{
	return 0;
}

short field_information::save_block_states(long *indices, short maximum_count)
{
	if (get_next_field())
	{
		return get_next_field()->save_block_states(indices, maximum_count);
	}

	return 0;
}

short field_information::restore_block_states(long const *indices, short count)
{
	field_information *next = get_next_field();

	if (next)
	{
		return next->restore_block_states(indices, count);
	}

	return 0;
}

void *field_information::fixup_address(void *element_address, field_address_type type) const
{
	match_assert(THIS_FILE, 88, offset!=NONE);

	return element_address ? offset_pointer(element_address, offset) : NULL;
}

void field_information::reset_field(void *field_address)
{
	if (!field_address)
	{
		field_address = address;
	}

	switch (field->type)
	{
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
		tag_field_set_block_index(field, field_address, NONE, false);
		break;
	case _field_tag_reference:
		tag_reference_set((tag_reference *)field_address, NONE, "");
		break;
	case _field_block:
		break;
	default:
		csmemset(field_address, 0, field_size());
		break;
	}
}

void field_information::reset_address(void *element_address)
{
	address = fixup_address(element_address, _field_address_type_4);
}

void field_information::copy_from_address(void const *source)
{
	copy_field_a_to_b(field, size, source, address);
}

void field_information::copy_to_address(void *destination) const
{
	copy_field_a_to_b(field, size, address, destination);
}

void field_information::copy_field_a_to_b(tag_field const *field, long size, void const *a, void *b)
{
	match_assert(THIS_FILE, 153, size!=NONE);

	switch (field->type)
	{
	case _field_tag_reference:
	{
		tag_reference const *reference = (tag_reference const *)a;

		tag_reference_set((tag_reference *)b, reference->group_tag, reference->name);
		break;
	}
	case _field_block:
	case _field_data:
		break;
	default:
		csmemcpy(b, a, size);
		break;
	}
}

char *field_information::get_visible_name(char *string, short maximum_length)
{
	return unpack_name_field(string, field->name, maximum_length, NONE);
}

char *field_information::get_units(char *string, short maximum_length)
{
	return unpack_name_field(string, field->name, maximum_length, ':');
}

char *field_information::get_help(char *string, short maximum_length)
{
	return unpack_name_field(string, field->name, maximum_length, '#');
}

char *field_information::unpack_name_field(char *string, char const *name, short maximum_length, char separator)
{
	short index = NONE;
	short length = 0;

	if (name)
	{
		if (separator != NONE)
		{
			index = 0;

			while (name[index] != separator && name[index])
			{
				index++;
			}
		}

		if (separator == NONE || name[index])
		{
			index++;

			while (length < maximum_length && name[index] && name[index] != '!' && name[index] != '#' && name[index] != '*' && name[index] != ':' && name[index] != '^' && name[index] != '~')
			{
				string[length] = name[index];
				index++;
				length++;
			}
		}
	}

	string[length] = 0;

	return string;
}

bool field_information::is_read_only() const
{
	return is_read_only(field->name);
}

bool field_information::is_really_read_only() const
{
	return false;
}

bool field_information::is_advanced() const
{
	return field->name && strrchr(field->name, '!');
}

bool field_information::is_block_name() const
{
	return field->name && strrchr(field->name, '^');
}

bool field_information::is_invisible() const
{
	return !tag_field_visible(field) || (field->name && (!strlen(field->name) || (!game_in_editor() && strrchr(field->name, '~'))));
}

void field_information::parse(file_parser *parser, void *field_address)
{
	real scale;
	char block_name[256];

	match_assert(THIS_FILE, 281, parser);

	if (!field_address)
	{
		field_address = address;
	}

	scale = 0.0f;

	switch (field->type)
	{
	case _field_string:
		parser->get_string((char *)field_address, 31, FIELD_DELIMITER);
		break;
	case _field_long_string:
		parser->get_string((char *)field_address, 255, FIELD_DELIMITER);
		break;
	case _field_string_id:
	{
		char string[128];

		parser->get_string(string, 127, FIELD_DELIMITER);
		*(string_id *)field_address = string_id_new(string);
		break;
	}
	case _field_old_string_id:
		parser->get_string(((c_old_string_id *)field_address)->m_string, 27, FIELD_DELIMITER);
		((c_old_string_id *)field_address)->rebuild();
		break;
	case _field_char_integer:
	case _field_byte_flags:
		parser->get_char_integer((char *)field_address, FIELD_DELIMITER);
		break;
	case _field_short_integer:
	case _field_word_flags:
		parser->get_short_integer((short *)field_address, FIELD_DELIMITER);
		break;
	case _field_long_integer:
	case _field_long_flags:
	case _field_rgb_color:
	case _field_argb_color:
		parser->get_long_integer((long *)field_address, FIELD_DELIMITER);
		break;
	case _field_real:
	{
		real value;

		parser->get_real(&value, FIELD_DELIMITER);
		tag_field_set_real(field, field_address, 0, value, false);
		break;
	}
	case _field_real_bounds:
	{
		real lower;
		real upper;

		parser->get_real(&lower, VALUE_DELIMITER);
		parser->get_real(&upper, FIELD_DELIMITER);
		tag_field_set_real(field, field_address, 0, lower, false);
		tag_field_set_real(field, field_address, 1, upper, false);
		break;
	}
	case _field_angle:
		scale = DEGREES_TO_RADIANS;
	case _field_real_fraction:
		parser->get_real((real *)field_address, FIELD_DELIMITER);

		if (scale != 0.0f)
		{
			*(real *)field_address *= scale;
		}
		break;
	case _field_tag:
		parser->get_tag((unsigned long *)field_address, FIELD_DELIMITER);
		break;
	case _field_enum:
	{
		char const **strings = ((enum_definition const *)field->definition)->strings;
		char string[MAXIMUM_TEXT_STRING_LENGTH + 1];
		bool found = false;
		short index;

		parser->get_string(string, MAXIMUM_TEXT_STRING_LENGTH, FIELD_DELIMITER);

		for (index = 0; index < ((enum_definition const *)field->definition)->count; index++)
		{
			if (!strcmp(strings[index], string))
			{
				found = true;
				break;
			}
		}

		if (found)
		{
			*(short *)field_address = index;
		}
		else
		{
			parser->set_error();
		}
		break;
	}
	case _field_point2d:
	case _field_short_integer_bounds:
	{
		short *values = (short *)field_address;

		parser->get_short_integer(&values[0], VALUE_DELIMITER);
		parser->get_short_integer(&values[1], FIELD_DELIMITER);
		break;
	}
	case _field_rectangle2d:
	{
		short *values = (short *)field_address;

		parser->get_short_integer(&values[0], VALUE_DELIMITER);
		parser->get_short_integer(&values[1], VALUE_DELIMITER);
		parser->get_short_integer(&values[2], VALUE_DELIMITER);
		parser->get_short_integer(&values[3], FIELD_DELIMITER);
		break;
	}
	case _field_real_euler_angles2d:
	case _field_angle_bounds:
		scale = DEGREES_TO_RADIANS;
	case _field_real_point2d:
	case _field_real_vector2d:
	case _field_real_fraction_bounds:
	{
		real *values = (real *)field_address;

		parser->get_real(&values[0], VALUE_DELIMITER);
		parser->get_real(&values[1], FIELD_DELIMITER);

		if (scale != 0.0f)
		{
			values[0] *= scale;
			values[1] *= scale;
		}
		break;
	}
	case _field_real_euler_angles3d:
		scale = DEGREES_TO_RADIANS;
	case _field_real_point3d:
	case _field_real_vector3d:
	case _field_real_plane2d:
	case _field_real_rgb_color:
	case _field_real_hsv_color:
	{
		real *values = (real *)field_address;

		parser->get_real(&values[0], VALUE_DELIMITER);
		parser->get_real(&values[1], VALUE_DELIMITER);
		parser->get_real(&values[2], FIELD_DELIMITER);

		if (scale != 0.0f)
		{
			values[0] *= scale;
			values[1] *= scale;
			values[2] *= scale;
		}
		break;
	}
	case _field_real_quaternion:
	case _field_real_plane3d:
	case _field_real_argb_color:
	case _field_real_ahsv_color:
	{
		real *values = (real *)field_address;

		parser->get_real(&values[0], VALUE_DELIMITER);
		parser->get_real(&values[1], VALUE_DELIMITER);
		parser->get_real(&values[2], VALUE_DELIMITER);
		parser->get_real(&values[3], FIELD_DELIMITER);
		break;
	}
	case _field_tag_reference:
	{
		tag_reference_definition const *definition = (tag_reference_definition const *)field->definition;
		char name[MAXIMUM_TEXT_STRING_LENGTH + 1];
		unsigned long group_tag;

		parser->get_string(name, MAXIMUM_TEXT_STRING_LENGTH, VALUE_DELIMITER);
		parser->get_tag(&group_tag, FIELD_DELIMITER);

		if (tag_valid_for_tag_reference(definition, group_tag))
		{
			tag_reference_set((tag_reference *)field_address, group_tag, name);
		}
		break;
	}
	case _field_block:
		match_halt(THIS_FILE, 473);
	case _field_data:
	{
		long size;

		parser->get_long_integer(&size, FIELD_DELIMITER);
		break;
	}
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
	{
		long index = NONE;

		parser->get_string(block_name, 31, VALUE_DELIMITER);
		parser->get_long_integer(&index, FIELD_DELIMITER);
		tag_field_set_block_index(field, field_address, index, false);
		break;
	}
	case _field_vertex_buffer:
	case _field_array_start:
	case _field_array_end:
	case _field_pad:
	case _field_skip:
	case _field_explanation:
		break;
	default:
		match_halt(THIS_FILE, 504);
		break;
	}

	if (parser->has_error())
	{
		char name[32];

		get_visible_name(name, 31);
		error(_error_silent, "coudn't parse %s field %s.", field_type_names[field->type], name);
	}
}

void field_information::print(file_reference *file, char *indent, void const *field_address)
{
	if (is_printable())
	{
		char field_name[33];
		char field_data[129];

		match_assert(THIS_FILE, 528, field->type>=0 && field->type<NUMBER_OF_TAG_FIELD_TYPES);

		get_visible_name(field_name, 32);
		to_string(field_data, 128, VALUE_DELIMITER, field_address, true);
		file_printf(file, "%s%s\t%s\t%s\r\n", indent, field_name, field_type_names[field->type], field_data);
	}
}

bool field_information::verify_parser(file_parser *parser)
{
	char next_field_name[MAXIMUM_TEXT_NAME_LENGTH + 1];
	char next_field_type[MAXIMUM_TEXT_NAME_LENGTH + 1];
	char matching_field_name[MAXIMUM_TEXT_NAME_LENGTH + 1];

	parser->advance_line();
	parser->get_string(next_field_name, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);
	parser->get_string(next_field_type, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);
	get_visible_name(matching_field_name, MAXIMUM_TEXT_NAME_LENGTH);

	if (!strcmp(next_field_name, matching_field_name))
	{
		if (strcmp(next_field_type, field_type_names[field->type]))
		{
			error(_error_silent, "expected type %s but got type %s", field_type_names[field->type], next_field_type);
			parser->set_error();
		}
	}
	else
	{
		error(_error_silent, "expected field %s but got field %s", matching_field_name, next_field_name);
		parser->set_error();
	}

	return !parser->has_error();
}

char *field_information::to_string(char *string, short maximum_length, char separator, void const *field_address, bool verbose)
{
	void const *parent_element;

	if (!field_address)
	{
		field_address = address;
	}

	parent_element = offset_pointer(field_address, -parent_element_offset());

	return format_field_name_with_block_reference(tag_info->tag_index, field, field_address, parent_element, get_parent_block(), string, maximum_length, verbose == true, separator);
}

long field_information::field_size() const
{
	return size;
}

bool field_information::is_printable()
{
	bool printable = false;

	if (field->name && strlen(field->name))
	{
		switch (field->type)
		{
		case _field_array_start:
		case _field_array_end:
		case _field_pad:
		case _field_skip:
		case _field_explanation:
			break;
		default:
			printable = true;
			break;
		}
	}

	return printable;
}

bool field_information::is_read_only(char const *name) const
{
#ifdef SAPIEN_BUILD
	return name && strrchr(name, '*');
#else
	return (name && strrchr(name, '*')) || tag_info->is_read_only();
#endif
}

field_information *field_information::get_next_field_filtered(bool (*filter)(field_information *)) const
{
	field_information *next = next_field;

	if (next && !filter(next))
	{
		return next->get_next_field_filtered(filter);
	}

	return next;
}

field_information *field_information::get_next_printable_field() const
{
	field_information *next = next_field;

	if (next && !next->is_printable())
	{
		next = next->get_next_printable_field();
	}

	return next;
}

tag_block *field_information::get_parent_block() const
{
	return parent_field ? parent_field->get_block() : tag_get_root_block(tag_info->tag_index);
}

block_information::block_information(block_information *parent_field, tag_field const *field, long offset, long size, void *address, tag_information *tag_info) :
	field_information(parent_field, field, offset, size, address, tag_info)
{
	element_index = 0;
	first_child_field = NULL;
	block_name_field = NULL;
}

block_information::~block_information()
{
}

long block_information::get_indent() const
{
	return 0;
}

short block_information::save_block_states(long *indices, short maximum_count)
{
	short result = NONE;

	match_assert(THIS_FILE, 692, indices);

	if (maximum_count > 0)
	{
		short child_count;

		indices[0] = element_index;
		child_count = get_first_child_field()->save_block_states(&indices[1], maximum_count - 1);

		if (child_count != NONE)
		{
			short next_count = get_next_field() ? get_next_field()->save_block_states(&indices[child_count + 1], maximum_count - child_count - 1) : 0;

			if (next_count != NONE)
			{
				result = next_count + child_count + 1;
			}
		}
	}

	return result;
}

short block_information::restore_block_states(long const *indices, short count)
{
	short result;

	match_assert(THIS_FILE, 719, indices);

	result = NONE;

	if (count > 0)
	{
		short child_count;

		if (get_block() && indices[0] >= 0 && indices[0] < get_block()->count)
		{
			set_element(indices[0]);
		}

		child_count = get_first_child_field()->restore_block_states(&indices[1], count - 1);

		if (child_count != NONE)
		{
			field_information *next = get_next_field();
			short next_count = next ? next->restore_block_states(&indices[child_count + 1], count - child_count - 1) : 0;

			if (next_count != NONE)
			{
				result = next_count + child_count + 1;
			}
		}
	}

	return result;
}

bool block_information::verify_text_header(file_parser *parser, long element_index)
{
	char element_header[MAXIMUM_TEXT_NAME_LENGTH + 1];

	parser->advance_line();
	parser->get_string(element_header, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

	if (strncmp(element_header, begin_element_string, BEGIN_ELEMENT_STRING_LENGTH) || atoi(&element_header[BEGIN_ELEMENT_STRING_LENGTH]) != element_index)
	{
		error(_error_silent, "failed to find block element %d", element_index);
		parser->set_error();
	}

	return !parser->has_error();
}

bool block_information::verify_text_footer(file_parser *parser, long element_index)
{
	char element_header[MAXIMUM_TEXT_NAME_LENGTH + 1];

	parser->advance_line();
	parser->get_string(element_header, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

	if (strncmp(element_header, end_element_string, END_ELEMENT_STRING_LENGTH) || atoi(&element_header[END_ELEMENT_STRING_LENGTH]) != element_index)
	{
		error(_error_silent, "failed to find end of block element %d", element_index);
		parser->set_error();
	}

	return !parser->has_error();
}

void block_information::parse(file_parser *parser, void *field_address)
{
	void *old_address = address;
	char block_name[MAXIMUM_TEXT_STRING_LENGTH + 1];
	long block_count;

	match_assert(THIS_FILE, 814, parser);

	if (!field_address)
	{
		field_address = address;
	}

	address = field_address;

	parser->get_string(block_name, MAXIMUM_TEXT_STRING_LENGTH, FIELD_DELIMITER);
	parser->get_long_integer(&block_count, FIELD_DELIMITER);

	if (!csstrnicmp(block_name, ((tag_block_definition const *)field->definition)->name, strlen(block_name)))
	{
		if (block_count >= 0 && block_count <= ((tag_block_definition const *)field->definition)->maximum_element_count)
		{
			long index;

			delete_all_elements();

			for (index = 0; index < block_count && !parser->has_error(); index++)
			{
				if (verify_text_header(parser, index))
				{
					if (new_element())
					{
						if (parser->is_current_version())
						{
							field_information *child_field;

							for (child_field = get_first_printable_child_field(); child_field && !parser->has_error(); child_field = child_field->get_next_printable_field())
							{
								if (child_field->verify_parser(parser))
								{
									child_field->parse(parser, NULL);
								}
							}

							if (!parser->has_error())
							{
								verify_text_footer(parser, index);
							}
						}
						else
						{
							bool found_end = false;

							while (parser->try_to_advance_line())
							{
								char field_name[MAXIMUM_TEXT_NAME_LENGTH + 1];
								char field_type[MAXIMUM_TEXT_NAME_LENGTH + 1];
								char visible_name[512];
								field_information *child_field;

								parser->get_string(field_name, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

								if (!strncmp(field_name, end_element_string, END_ELEMENT_STRING_LENGTH))
								{
									if (atoi(&field_name[END_ELEMENT_STRING_LENGTH]) == index)
									{
										found_end = true;
									}
									break;
								}

								parser->get_string(field_type, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

								for (child_field = get_first_printable_child_field(); child_field; child_field = child_field->get_next_printable_field())
								{
									if (!strcmp(child_field->get_visible_name(visible_name, MAXIMUM_TEXT_NAME_LENGTH), field_name))
									{
										if (strcmp(field_type_names[child_field->field->type], field_type))
										{
											error(_error_silent, "warning: converting a field of type %s to one of type %s.", field_type, field_type_names[child_field->field->type]);
										}

										child_field->parse(parser, get_element_field(index, child_field, NULL));
										break;
									}
								}
							}

							if (!found_end)
							{
								error(_error_silent, "failed to find end of block element %d", index);
								parser->set_error();
							}
						}
					}
					else
					{
						error(_error_silent, "failed to create block element.");
						parser->set_error();
					}
				}
			}

			if (!parser->has_error() && block_count > 0)
			{
				set_element(0);
			}
		}
		else
		{
			error(_error_silent, "block count out of range.");
			parser->set_error();
		}
	}

	address = old_address;
}

void block_information::print_text_header(file_reference *file, char *indent, long element_index)
{
	file_printf(file, "%s%s%d\r\n", indent, begin_element_string, element_index);
}

void block_information::print_text_footer(file_reference *file, char *indent, long element_index)
{
	file_printf(file, "%s%s%d\r\n", indent, end_element_string, element_index);
}

void block_information::print(file_reference *file, char *indent, void const *field_address)
{
	void *old_address = address;
	char indented_line_prefix[33];
	long index;

	field_information::print(file, indent, field_address);

	csstrnzcpy(indented_line_prefix, indent, sizeof(indented_line_prefix));
	csstrnzcat(indented_line_prefix, "    ", sizeof(indented_line_prefix));

	if (!field_address)
	{
		field_address = address;
	}

	address = (void *)field_address;

	for (index = 0; index < get_block()->count; index++)
	{
		field_information *child_field;

		print_text_header(file, indent, index);

		for (child_field = get_first_child_field(); child_field; child_field = child_field->get_next_field())
		{
			child_field->print(file, indented_line_prefix, get_element_field(index, child_field, NULL));
		}

		print_text_footer(file, indent, index);
	}

	address = old_address;
}

void block_information::reset_address(void *element_address)
{
	field_information::reset_address(element_address);

	if (get_block() && get_block()->count > 0)
	{
		long new_index;

		if (element_index < 0)
		{
			new_index = 0;
		}
		else
		{
			new_index = ((tag_block *)address)->count - 1;

			if (element_index <= new_index)
			{
				new_index = element_index;
			}
		}

		set_element(new_index);
	}
	else
	{
		set_element(NONE);
	}
}

field_information *block_information::get_first_child_field()
{
	match_assert(THIS_FILE, 1051, field->type==_field_block);

	return first_child_field;
}

field_information *block_information::get_first_child_field_filtered(bool (*filter)(field_information *))
{
	field_information *child_field = get_first_child_field();

	if (!filter(child_field))
	{
		child_field = child_field->get_next_field_filtered(filter);
	}

	return child_field;
}

field_information *block_information::get_first_printable_child_field()
{
	field_information *child_field = get_first_child_field();

	if (!child_field->is_printable())
	{
		child_field = child_field->get_next_printable_field();
	}

	return child_field;
}

void block_information::set_element(long new_index)
{
	void *element;
	field_information *child_field;

	match_assert(THIS_FILE, 1086, field);
	match_assert(THIS_FILE, 1087, field->type==_field_block);
	match_assert(THIS_FILE, 1088, field->definition);
	match_assert(THIS_FILE, 1089, new_index==NONE || (address && new_index>=0 && new_index<((struct tag_block *)address)->count));

	child_field = get_first_child_field();
	element = new_index != NONE ? tag_block_get_element((tag_block *)address, new_index) : NULL;

	while (child_field)
	{
		child_field->reset_address(element);
		child_field = child_field->get_next_field();
	}

	element_index = new_index;
}

void *block_information::get_element_field(long index, field_information *child_field, tag_block *block)
{
	tag_field_scan_state state;
	tag_field const *fields;
	void *element;
	void *result;

	if (!block)
	{
		block = get_block();
	}

	match_assert(THIS_FILE, 1142, field);
	match_assert(THIS_FILE, 1143, field->type==_field_block);
	match_assert(THIS_FILE, 1144, field->definition);

	fields = ((tag_block_definition const *)field->definition)->current_field_set->field_ptr;
	result = NULL;
	element = index != NONE && index < block->count ? tag_block_get_element(block, index) : NULL;

	tag_field_scan_state_new(&state, fields, element);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		if (child_field->field == state.field)
		{
			result = state.address;
		}
	}

	return result;
}

tag_block *block_information::get_block()
{
	return (tag_block *)address;
}

long block_information::get_element()
{
	return element_index;
}

bool block_information::new_element()
{
	long new_index = tag_block_add_element((tag_block *)address);

	if (new_index != NONE)
	{
		set_element(new_index);
		tags_interface::tag_set_modified(tag_info->tag_index, true);
	}

	return new_index != NONE;
}

bool block_information::insert_element()
{
	long new_index = tag_block_insert_element((tag_block *)address, element_index);

	if (new_index != NONE)
	{
		set_element(new_index);
		tags_interface::tag_set_modified(tag_info->tag_index, true);
	}

	return new_index != NONE;
}

bool block_information::duplicate_element()
{
	long new_index = tag_block_duplicate_element((tag_block *)address, element_index);

	if (new_index != NONE)
	{
		set_element(new_index);
		tags_interface::tag_set_modified(tag_info->tag_index, true);
	}

	return new_index != NONE;
}

void block_information::delete_element()
{
	tag_info->delete_element(get_block(), element_index);
	set_element(MIN(element_index, get_block()->count - 1));
	tags_interface::tag_set_modified(tag_info->tag_index, true);
}

void block_information::delete_all_elements()
{
	tag_info->delete_all_elements(get_block());
	set_element(NONE);
	tags_interface::tag_set_modified(tag_info->tag_index, true);
}

tag_information::tag_information()
{
	root_field = new tag_field;
	document = NULL;
	fields = NULL;
	root_block = NULL;
	tag_index = NONE;
}

tag_information::~tag_information()
{
	delete root_field;
}

char const *tag_information::get_name() const
{
	return tag_index != NONE ? tag_get_name(tag_index) : "";
}

unsigned long tag_information::get_group_tag() const
{
	return group_tag;
}

tag_group const *tag_information::get_group() const
{
	tag_group const *group = tag_group_get(get_group_tag());

	match_assert(THIS_FILE, 1273, group);

	return group;
}

bool tag_information::is_read_only() const
{
	return tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
}

bool tag_information::tag_new(unsigned long group_tag, char const *name)
{
	this->group_tag = group_tag;

	if (name)
	{
		tag_index = tags_interface::tag_new(group_tag, name);
	}
	else
	{
		tag_index = NONE;
	}

	if (tag_index != NONE || !name)
	{
		if (create_tag_fields())
		{
			return true;
		}

		tag_close();
	}

	return false;
}

bool tag_information::tag_open(unsigned long group_tag, char const *name)
{
	this->group_tag = group_tag;
	tag_index = tags_interface::tag_open(group_tag, name);

	if (tag_index != NONE)
	{
		if (create_tag_fields())
		{
			return true;
		}

		tag_close();
	}

	return false;
}

bool tag_information::tag_save(char const *name)
{
	if (tag_index != NONE)
	{
		bool success = true;

		if (name && strcmp(name, tag_get_name(tag_index)))
		{
			success = tag_rename(tag_index, name);
		}

		if (success && tags_interface::tag_save(tag_index))
		{
			return true;
		}
	}

	return false;
}

bool tag_information::tag_reset()
{
	delete_tag_fields();

	return create_tag_fields();
}

void tag_information::tag_resync()
{
	root_block->address = tag_get_root_block(tag_index);
	root_block->set_element(0);
}

void tag_information::tag_close()
{
	delete_tag_fields();
	tags_interface::tag_close(tag_index);
	tag_index = NONE;
}

bool tag_information::tag_import(char const *path)
{
	bool success = false;
	file_reference file;
	unsigned long size;
	char *data;

	file_reference_create_from_path(&file, path, false);
	data = (char *)file_read_into_memory(&file, &size);

	if (data)
	{
		data[size - 1] = 0;

		file_parser parser(data);
		char group_name[MAXIMUM_TEXT_NAME_LENGTH + 1];
		tag_group const *group;

		parser.advance_line();
		parser.get_string(group_name, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);
		group = tags_interface::find_tag_group(group_name);

		if (group)
		{
			char name[MAXIMUM_TEXT_NAME_LENGTH + 1];

			parser.get_string(name, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

			if (tag_new(group->group_tag, name))
			{
				parse(&parser);

				if (parser.has_error())
				{
					tag_close();
				}
				else
				{
					success = true;
				}
			}
		}

		match_free(THIS_FILE, 1469, data);
	}

	return success;
}

void tag_information::parse(file_parser *parser)
{
	short parse_version;

	parser->advance_line();
	parser->get_short_integer(&parse_version, FIELD_DELIMITER);
	parser->set_current_version(get_group()->version == parse_version);

	if (!parser->is_current_version())
	{
		error(_error_silent, "Version mismatch. Attempting maximally invasive emergency surgery.");
	}

	if (parser->is_current_version())
	{
		field_information *field_info;

		for (field_info = get_first_printable_field(); field_info && !parser->has_error(); field_info = field_info->get_next_printable_field())
		{
			if (field_info->verify_parser(parser))
			{
				field_info->parse(parser, NULL);
			}
		}
	}
	else
	{
		while (parser->try_to_advance_line())
		{
			char next_field_name[MAXIMUM_TEXT_NAME_LENGTH + 1];
			char next_field_type[MAXIMUM_TEXT_NAME_LENGTH + 1];
			char visible_namebuf[512];
			field_information *field_info;

			parser->get_string(next_field_name, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);
			parser->get_string(next_field_type, MAXIMUM_TEXT_NAME_LENGTH, FIELD_DELIMITER);

			for (field_info = get_first_printable_field(); field_info; field_info = field_info->get_next_printable_field())
			{
				if (!strcmp(field_info->get_visible_name(visible_namebuf, MAXIMUM_TEXT_NAME_LENGTH), next_field_name))
				{
					if (strcmp(field_type_names[field_info->field->type], next_field_type))
					{
						error(_error_silent, "warning: converting a field of type %s to one of type %s.", next_field_type, field_type_names[field_info->field->type]);
					}

					field_info->parse(parser, NULL);
					break;
				}
			}
		}
	}
}

field_information *tag_information::get_first_field()
{
	return fields;
}

field_information *tag_information::get_first_field_filtered(bool (*filter)(field_information *))
{
	field_information *field_info = get_first_field();

	if (!filter(field_info))
	{
		field_info = field_info->get_next_field_filtered(filter);
	}

	return field_info;
}

field_information *tag_information::get_first_printable_field()
{
	field_information *field_info = get_first_field();

	if (!field_info->is_printable())
	{
		field_info = field_info->get_next_printable_field();
	}

	return field_info;
}

int tag_information::filtered_field_count(bool (*filter)(field_information *))
{
	field_information *field_info;
	int count = 0;

	for (field_info = get_first_field(); field_info; field_info = field_info->get_next_field())
	{
		if (filter(field_info))
		{
			count++;
		}
	}

	return count;
}

/* finds the block field with this tag block, among a field and those after it */
block_information *tag_information::find_block_information(field_information *first_field, tag_block *block)
{
	field_information *field_info;
	block_information *result = NULL;

	for (field_info = first_field; field_info; field_info = field_info->get_next_field())
	{
		if (field_info->field->type == _field_block && field_info->address == block)
		{
			result = (block_information *)field_info;
			break;
		}
	}

	return result;
}

block_information *tag_information::tag_block_index_resolve(field_information const *block_index_field_info)
{
	block_information *parent_field;
	block_information *block_info = NULL;
	tag_block *parent_block;
	tag_block *block;

	match_assert(THIS_FILE, 1618, block_index_field_info);
	match_assert(THIS_FILE, 1621, block_index_field_info->field->type==_field_short_block_index || block_index_field_info->field->type==_field_long_block_index || block_index_field_info->field->type==_field_short_block_index_custom_search || block_index_field_info->field->type==_field_long_block_index_custom_search);
	match_assert(THIS_FILE, 1622, block_index_field_info->address);

	parent_field = block_index_field_info->get_parent_field();
	parent_block = parent_field && parent_field->field && parent_field->field->type == _field_block ? parent_field->get_block() : NULL;
	block = tag_block_index_resolve_with_reference(block_index_field_info->tag_info->tag_index, block_index_field_info->field, block_index_field_info->address, offset_pointer(block_index_field_info->address, -block_index_field_info->parent_element_offset()), parent_block);

	for (parent_field = block_index_field_info->get_parent_field(); parent_field; parent_field = parent_field->get_parent_field())
	{
		block_info = find_block_information(parent_field->get_first_child_field(), block);

		if (block_info)
		{
			break;
		}
	}

	if (!block_info)
	{
		block_info = find_block_information(block_index_field_info->tag_info->get_first_field(), block);
	}

	return block_info;
}

bool tag_information::create_tag_fields()
{
	bool success = false;
	tag_field *block_fields = get_group()->header_block_definition->current_field_set->field_ptr;
	void *address = tag_index != NONE ? tag_get(NONE, tag_index) : NULL;
	tag_group const *group = tag_group_get(group_tag);

	root_field->name = group->name;
	root_field->definition = group->header_block_definition;
	root_field->type = _field_block;

	match_assert(THIS_FILE, 1714, fields==NULL);

	root_block = new block_information(NULL, root_field, 0, sizeof(tag_block), address ? tag_get_root_block(tag_index) : NULL, this);

	if (create_tag_fields_recursive(NULL, &fields, block_fields, address))
	{
		root_block->first_child_field = fields;
		root_block->set_element(address ? 0 : NONE);
		success = true;
	}
	else
	{
		delete_tag_fields();
	}

	return success;
}

void tag_information::destroy_tag_field_information(field_information *first_field)
{
	while (first_field)
	{
		field_information *field_info;

		if (first_field->field->type == _field_block)
		{
			block_information *block_info = (block_information *)first_field;

			if (dynamic_cast<block_information *>(first_field) && block_info->first_child_field)
			{
				destroy_tag_field_information(block_info->first_child_field);
			}
		}

		field_info = first_field;
		first_field = first_field->next_field;
		delete field_info;
	}
}

bool tag_information::set_field_info(tag_field const *new_fields, void *address, bool include_blocks)
{
	field_information *last_field = NULL;
	bool success = true;
	tag_field_scan_state state;

	match_assert(THIS_FILE, 1893, new_fields);

	delete_tag_fields();

	tag_field_scan_state_new(&state, new_fields, address);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		if (include_blocks || state.field->type != _field_block)
		{
			field_information *field_info = new field_information(NULL, state.field, state.offset - state.size, state.size, state.address, this);

			if (!field_info)
			{
				success = false;
				break;
			}

			if (last_field)
			{
				last_field->next_field = field_info;
			}
			else
			{
				fields = field_info;
			}

			last_field = field_info;
		}
	}

	return success;
}

bool tag_information::reset_address(void *address)
{
	field_information *field_info = fields;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, field_info->field, address);
	tag_field_scan_state_add_all_field_types(&state);

	do
	{
		if (!tag_field_scan(&state))
		{
			break;
		}

		if (field_info->field == state.field)
		{
			field_info->address = state.address;
			field_info = field_info->get_next_field();
		}
	}
	while (field_info);

	match_assert(THIS_FILE, 1960, !field_info);

	return true;
}

void tag_information::delete_element(tag_block *block, long index)
{
	match_assert(THIS_FILE, 1989, index>=0&&index<block->count);
	match_assert(THIS_FILE, 1990, block);

	delete_element_recursive(block, index);
	tag_block_delete_element(block, index);
}

void tag_information::delete_all_elements(tag_block *block)
{
	match_assert(THIS_FILE, 1998, block);

	delete_element_recursive(block, NONE);
	tag_block_delete_all_elements(block);
}

/* corrects the block indices of the tag before an element of a block, or all of them (NONE), is deleted */
void tag_information::delete_element_recursive(tag_block *block, long index)
{
	recursive_field_iterator field_iter(tag_index);

	field_iter.add_scan_type(_field_short_block_index);
	field_iter.add_scan_type(_field_short_block_index_custom_search);
	field_iter.add_scan_type(_field_long_block_index);
	field_iter.add_scan_type(_field_long_block_index_custom_search);

	while (field_iter.next())
	{
		tag_field_scan_state &state = field_iter.get();

		if (tag_field_matches_block_definition(state.field, block->definition, false) && block == ::tag_block_index_resolve(tag_index, state.field, state.address, state.base_address))
		{
			long block_index = tag_field_get_block_index(state.field, state.address, false);

			if (index == NONE || block_index == index)
			{
				block_index = NONE;
			}
			else if (block_index > index)
			{
				block_index--;
			}

			tag_field_set_block_index(state.field, state.address, block_index, false);
		}
	}
}

bool tag_information::create_tag_fields_recursive(block_information *parent_field, field_information **first_created_field, tag_field *fields, void *address)
{
	field_information **last_next_field_info = first_created_field;
	tag_field_scan_state state;

	match_assert(THIS_FILE, 2047, first_created_field);
	match_assert(THIS_FILE, 2048, *first_created_field==NULL);
	match_assert(THIS_FILE, 2049, fields);

	tag_field_scan_state_new(&state, fields, address);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		field_information *field_info;

		match_assert(THIS_FILE, 2056, last_next_field_info);
		match_assert(THIS_FILE, 2057, *last_next_field_info==NULL);

		field_info = custom_field_info_create(&state, parent_field, &last_next_field_info);

		if (!field_info)
		{
			if (state.field->type == _field_block)
			{
				block_information *block_info = new block_information(parent_field, state.field, state.offset - state.size, state.size, state.address, this);
				tag_field *block_fields;
				tag_block *block;
				void *element;

				match_assert(THIS_FILE, 2068, block_info->field->definition);

				block = block_info->get_block();
				block_fields = ((tag_block_definition const *)block_info->field->definition)->current_field_set->field_ptr;

				if (block && block->count > 0)
				{
					block_info->element_index = 0;
					element = tag_block_get_element(block, 0);
				}
				else
				{
					element = NULL;
				}

				create_tag_fields_recursive(block_info, &block_info->first_child_field, block_fields, element);
				*last_next_field_info = block_info;
				field_info = block_info;
			}
			else
			{
				field_info = new field_information(parent_field, state.field, state.offset - state.size, state.size, state.address, this);
				*last_next_field_info = field_info;
			}

			if (!field_info)
			{
				return false;
			}
		}

		if (parent_field && field_info->is_block_name())
		{
			parent_field->block_name_field = field_info;
		}

		last_next_field_info = &field_info->next_field;
	}

	return true;
}
