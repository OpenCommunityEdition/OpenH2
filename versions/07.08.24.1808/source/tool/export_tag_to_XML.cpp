/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_windows.h"
#include "memory/crc.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_helpers.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\export_tag_to_XML.cpp"

#define TAGS_DIRECTORY "\\tags\\"
#define TEMPORARY_FILE_EXTENSION ".tmp"

#define RADIANS_TO_DEGREES 57.29578f

enum
{
	MAXIMUM_EXPORT_FIELD_NAME_LENGTH = 32,
	MAXIMUM_EXPORT_VALUE_LENGTH = 128,
	MAXIMUM_EXPORT_INDENT_LENGTH = 32
};

/* ---------- prototypes */

void export_tag_to_xml(char **argv);
static void export_tag(c_formatted_output *output, char const *tag_path, char const *indent);
static char *tag_block_index_to_string(long tag_index, tag_block const *block, long block_index, char *string, long maximum_string_length);

/* ---------- code */

void export_tag_to_xml(char **argv)
{
	c_static_string<260> output_path;
	s_file_reference file;
	unsigned long dwErrorCode = 0;

	match_assert(THIS_FILE, 55, argv[0] && argv[1]);

	output_path = argv[1];
	file_reference_create_from_path(&file, output_path, false);

	if (!file_exists(&file))
	{
		file_create(&file);
	}

	if (file_open(&file, FLAG(_permission_write_bit), &dwErrorCode))
	{
		c_file_formatted_output *output = new c_file_formatted_output(&file);

		export_tag(output, argv[0], NULL);
		delete output;
		file_close(&file);
	}
	else
	{
		wprintf(c_string_resource(2863).c_str());
	}
}

/* one part of name:units#description: what follows the delimiter, or the name itself if the delimiter is NONE */
static char *tag_field_name_get_part(char *part, char const *field_name, short maximum_part_length, char delimiter)
{
	short index = NONE;
	short length = 0;

	if (field_name)
	{
		if (delimiter != NONE)
		{
			for (index = 0; field_name[index] != delimiter && field_name[index]; index++)
			{
			}
		}

		if (delimiter == NONE || field_name[index])
		{
			for (index++; length < maximum_part_length - 1
				&& field_name[index]
				&& field_name[index] != '#'
				&& field_name[index] != '*'
				&& field_name[index] != ':'
				&& field_name[index] != '^'
				&& field_name[index] != '~'
				&& field_name[index] != '|'; index++, length++)
			{
				part[length] = field_name[index];
			}
		}
	}

	part[length] = '\0';

	return part;
}

static inline bool is_printable(tag_field const *field)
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

static char *tag_field_value_to_string(char *string, tag_field const *field, short maximum_string_length, char separator, void const *address, long tag_index, long parent_offset)
{
	real scale = 1.0f;

	switch (field->type)
	{
	case _field_string:
	case _field_long_string:
		csstrnzcpy(string, (char const *)address, maximum_string_length);
		break;
	case _field_string_id:
	{
		char temp_string_buffer[128];

		string_id_get_string(*(string_id const *)address, temp_string_buffer);
		csstrnzcpy(string, temp_string_buffer, maximum_string_length);
		break;
	}
	case _field_old_string_id:
	{
		char temp_string_buffer[128];

		string_id_get_string(*(string_id const *)address, temp_string_buffer);
		csstrnzcpy(string, temp_string_buffer, maximum_string_length);
		break;
	}
	case _field_char_integer:
		csnzprintf(string, maximum_string_length, "%d", *(char const *)address);
		break;
	case _field_byte_flags:
	case _field_byte_block_flags:
		csnzprintf(string, maximum_string_length, "%d", *(byte const *)address);
		break;
	case _field_short_integer:
	case _field_word_flags:
	case _field_word_block_flags:
		csnzprintf(string, maximum_string_length, "%d", *(short const *)address);
		break;
	case _field_long_integer:
	case _field_long_flags:
	case _field_long_block_flags:
	case _field_rgb_color:
	case _field_argb_color:
		csnzprintf(string, maximum_string_length, "%d", *(long const *)address);
		break;
	case _field_angle:
		scale = RADIANS_TO_DEGREES;
	case _field_real:
		csnzprintf(string, maximum_string_length, "%.4f", *(real const *)address * scale);
		break;
	case _field_real_bounds:
		csnzprintf(string, maximum_string_length, "%.4f%c%.4f", tag_field_get_real(field, address, 0), separator, tag_field_get_real(field, address, 1));
		break;
	case _field_real_fraction:
		csnzprintf(string, maximum_string_length, "%.4f", *(real const *)address * scale);
		break;
	case _field_tag:
		tag_to_string(*(unsigned long const *)address, string);
		break;
	case _field_char_enum:
	case _field_enum:
	case _field_long_enum:
	{
		long value = tag_field_get_enum(field, address);
		enum_definition const *definition = (enum_definition const *)field->definition;

		if (definition && PIN(value, 0, definition->count - 1) == value)
		{
			csstrnzcpy(string, definition->strings[value], maximum_string_length);
		}
		else
		{
			csstrnzcpy(string, " ", maximum_string_length);
		}
		break;
	}
	case _field_point2d:
	case _field_short_integer_bounds:
	{
		short const *values = (short const *)address;

		csnzprintf(string, maximum_string_length, "%d%c%d", values[0], separator, values[1]);
		break;
	}
	case _field_rectangle2d:
	{
		short const *values = (short const *)address;

		csnzprintf(string, maximum_string_length, "%d%c%d%c%d%c%d", values[0], separator, values[1], separator, values[2], separator, values[3]);
		break;
	}
	case _field_real_euler_angles2d:
	case _field_angle_bounds:
		scale = RADIANS_TO_DEGREES;
	case _field_real_point2d:
	case _field_real_vector2d:
	case _field_real_fraction_bounds:
	{
		real const *values = (real const *)address;

		csnzprintf(string, maximum_string_length, "%.4f%c%.4f", values[0] * scale, separator, values[1] * scale);
		break;
	}
	case _field_real_euler_angles3d:
		scale = RADIANS_TO_DEGREES;
	case _field_real_point3d:
	case _field_real_vector3d:
	case _field_real_plane2d:
	case _field_real_rgb_color:
	case _field_real_hsv_color:
	{
		real const *values = (real const *)address;

		csnzprintf(string, maximum_string_length, "%.4f%c%.4f%c%.4f", values[0] * scale, separator, values[1] * scale, separator, values[2] * scale);
		break;
	}
	case _field_real_quaternion:
	case _field_real_plane3d:
	case _field_real_argb_color:
	case _field_real_ahsv_color:
	{
		real const *values = (real const *)address;

		csnzprintf(string, maximum_string_length, "%.4f%c%.4f%c%.4f%c%.4f", values[0], separator, values[1], separator, values[2], separator, values[3]);
		break;
	}
	case _field_tag_reference:
		match_vassert(THIS_FILE, 324, false, "Tag reference should be passed into this function.");
		break;
	case _field_block:
		csnzprintf(string, maximum_string_length, "$$$%c%d", separator, ((tag_block const *)address)->count);
		break;
	case _field_data:
	{
		tag_data const *data = (tag_data const *)address;

		if (data->offset_from_base_address != NONE)
		{
			unsigned long checksum;

			crc_new(&checksum);
			crc_checksum_buffer(&checksum, tag_data_get_address(data), data->size);
			csnzprintf(string, maximum_string_length, "checksum: %x", checksum);
		}
		else
		{
			csnzprintf(string, maximum_string_length, "%d", data->size);
		}
		break;
	}
	case _field_char_block_index:
	case _field_char_block_index_custom_search:
	case _field_short_block_index:
	case _field_short_block_index_custom_search:
	case _field_long_block_index:
	case _field_long_block_index_custom_search:
		match_vassert(THIS_FILE, 356, false, "Block index fields should never be passed to this function.");
		break;
	case _field_vertex_buffer:
	case _field_useless_pad:
	case _field_custom:
		csstrnzcpy(string, "<unknown />", maximum_string_length);
		break;
	case _field_array_start:
	case _field_array_end:
	case _field_pad:
	case _field_skip:
	case _field_explanation:
		match_vassert(THIS_FILE, 370, false, "These should be handled in is_printable");
	default:
		match_unreachable(THIS_FILE, 373);
	}

	return string;
}

static void export_field(c_formatted_output *output, char const *indent, tag_field const *field, void const *address, long tag_index, long parent_offset)
{
	char field_name[MAXIMUM_EXPORT_FIELD_NAME_LENGTH + 1];
	char field_data[MAXIMUM_EXPORT_VALUE_LENGTH + 1];

	match_assert(THIS_FILE, 390, is_printable(field));
	match_assert(THIS_FILE, 392, field->type>=0 && field->type<NUMBER_OF_TAG_FIELD_TYPES);

	tag_field_name_get_part(field_name, field->name, MAXIMUM_EXPORT_FIELD_NAME_LENGTH, NONE);

	if (field->type == _field_tag_reference)
	{
		c_static_string<260> temp_string(((tag_reference const *)address)->name);

		if (temp_string.length() == 0)
		{
			output->printf("%s<tag_reference name=\"%s\" />\r\n", indent, field_name);
		}
		else
		{
			char tag_string[5];

			output->printf("%s<tag_reference name=\"%s\" type=\"%s\">%s</tag_reference>\r\n", indent, field_name, tag_to_string(((tag_reference const *)address)->group_tag, tag_string), ((tag_reference const *)address)->name);
		}
	}
	else if (field->type == _field_char_block_index
		|| field->type == _field_char_block_index_custom_search
		|| field->type == _field_short_block_index
		|| field->type == _field_short_block_index_custom_search
		|| field->type == _field_long_block_index
		|| field->type == _field_long_block_index_custom_search)
	{
		tag_block const *block = tag_block_index_resolve(tag_index, field, address, offset_pointer((void *)address, -parent_offset));
		long block_index = tag_field_get_block_index(field, address);
		char block_reference[MAXIMUM_EXPORT_VALUE_LENGTH + 1];
		char *reference_name = tag_block_index_to_string(tag_index, block, block_index, block_reference, MAXIMUM_EXPORT_VALUE_LENGTH);

		/* the original writes the type as the name and the name as the type */
		if (!reference_name)
		{
			output->printf("%s<block_index name=\"%s\" type=\"%s\" index=\"%ld\">%s</block_index>\r\n", indent, tag_field_type_name(field->type), field_name, block_index, "NONE");
		}
		else
		{
			output->printf("%s<block_index name=\"%s\" type=\"%s\" index=\"%ld\">%s</block_index>\r\n", indent, tag_field_type_name(field->type), field_name, block_index, block_reference);
		}
	}
	else
	{
		tag_field_value_to_string(field_data, field, MAXIMUM_EXPORT_VALUE_LENGTH, ',', address, tag_index, parent_offset);
		output->printf("%s<field name=\"%s\" type=\"%s\">%s</field>\r\n", indent, field_name, tag_field_type_name(field->type), field_data);
	}
}

/* the name is a guess */
static char *tag_block_index_to_string(long tag_index, tag_block const *block, long block_index, char *string, long maximum_string_length)
{
	if (block && block_index >= 0 && block_index < block->count)
	{
		csstrnzcpy(string, block->definition->name, maximum_string_length);
	}
	else if (block_index == NONE)
	{
		csstrnzcpy(string, "NONE", maximum_string_length);
	}
	else
	{
		csstrnzcpy(string, "BAD", maximum_string_length);
	}

	return string;
}

static void export_fields(c_formatted_output *output, char const *indent, tag_field const *fields, void const *address, long tag_index)
{
	tag_field_scan_state state;

	match_assert(THIS_FILE, 452, fields);

	tag_field_scan_state_new(&state, fields, address);
	tag_field_scan_state_add_all_field_types(&state);

	while (tag_field_scan(&state))
	{
		if (is_printable(state.field))
		{
			if (state.field->type == _field_block)
			{
				char block_name[MAXIMUM_EXPORT_FIELD_NAME_LENGTH + 1];
				char indented_line_prefix[MAXIMUM_EXPORT_INDENT_LENGTH + 1];

				tag_field_name_get_part(block_name, state.field->name, MAXIMUM_EXPORT_FIELD_NAME_LENGTH, NONE);
				output->printf("%s<block name=\"%s\">\r\n", indent, block_name);
				csstrnzcpy(indented_line_prefix, indent, sizeof(indented_line_prefix));
				csstrnzcat(indented_line_prefix, "\t", sizeof(indented_line_prefix));

				tag_block const *block = (tag_block const *)state.address;

				for (long element_index = 0; element_index < block->count; element_index++)
				{
					void const *element = tag_block_get_element(block, element_index);
					char field_indented_line_prefix[MAXIMUM_EXPORT_INDENT_LENGTH + 1];

					output->printf("%s<element>\r\n", indented_line_prefix);
					csstrnzcpy(field_indented_line_prefix, indented_line_prefix, sizeof(field_indented_line_prefix));
					csstrnzcat(field_indented_line_prefix, "\t", sizeof(field_indented_line_prefix));
					export_fields(output, field_indented_line_prefix, block->definition->current_field_set->field_ptr, element, tag_index);
					output->printf("%s</element>\r\n", indented_line_prefix);
				}

				output->printf("%s</block>\r\n", indent);
			}
			else
			{
				export_field(output, indent, state.field, state.address, tag_index, state.base_address_offset);
			}
		}
	}
}

/* "name.group.tmp" becomes "name_temp.group" */
static c_static_string<260> get_temporary_tag_path(c_static_string<260> path)
{
	c_static_string<260> path_extension;
	c_static_string<260> path_to_input_temp;
	long extension_index = path.index_of(".");

	path.substring(extension_index, path.length() - extension_index - strlen(TEMPORARY_FILE_EXTENSION), &path_extension);
	path.substring(0, extension_index, &path_to_input_temp);
	path_to_input_temp.append("_temp");
	path_to_input_temp.append(path_extension.get_string());

	return path_to_input_temp;
}

static void export_tag(c_formatted_output *output, char const *tag_path, char const *indent)
{
	bool renamed = false;
	s_file_reference tag_file;
	c_static_string<260> full_path(tag_path);
	c_static_string<260> path_id;
	c_static_string<260> path_to_input;
	unsigned long tag_name_index = full_path.index_of(TAGS_DIRECTORY) + strlen(TAGS_DIRECTORY);

	if (tag_name_index > strlen(TAGS_DIRECTORY) - 1)
	{
		s_file_reference temp_file;
		char rename_back_filename[256] = { 0 };

		if (full_path.index_of(TEMPORARY_FILE_EXTENSION) > 0)
		{
			c_static_string<260> path_extension;
			c_static_string<260> file_name;
			s_file_reference renamed_file;
			char file_name_with_extension[256] = { 0 };

			renamed = true;
			file_reference_create_from_path(&temp_file, tag_path, false);
			file_reference_get_filename(&temp_file, rename_back_filename);
			path_to_input = get_temporary_tag_path(full_path);
			file_reference_create_from_path(&renamed_file, path_to_input.get_string(), false);
			file_reference_get_filename(&renamed_file, file_name_with_extension);
			file_set_writeable(&temp_file, true);
			file_rename(&temp_file, file_name_with_extension);
			path_to_input.substring(tag_name_index, path_to_input.length() - tag_name_index, &path_to_input);
		}
		else
		{
			full_path.substring(tag_name_index, full_path.length() - tag_name_index, &path_to_input);
		}

		{
			char extension[256] = { 0 };
			unsigned long group_tag;
			long extension_index = full_path.index_of(".");

			full_path.substring(tag_name_index, extension_index - tag_name_index, &path_id);
			file_reference_create_from_path(&tag_file, path_to_input.get_string(), false);
			file_reference_get_name(&tag_file, FLAG(_name_extension_bit), extension);
			group_tag = group_name_to_group_tag(extension);

			if (group_tag != NONE)
			{
				char tag_name[256] = { 0 };
				long tag_index;

				file_reference_get_name(&tag_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), tag_name);
				tag_index = tag_load(group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_without_postprocess_bit));

				if (tag_index != NONE)
				{
					tag_group const *group = tag_group_get(group_tag);
					char indented_line_prefix[MAXIMUM_EXPORT_INDENT_LENGTH + 1] = { 0 };

					if (!indent)
					{
						indent = "";
					}

					output->printf("%s<%s>\r\n", indent, "?xml version=\"1.0\"?");
					output->printf("%s<tag group=\"%s\" id=\"%s\" version=\"%d\">\r\n", indent, group->name, path_id.get_string(), group->version);
					csstrnzcpy(indented_line_prefix, indent, sizeof(indented_line_prefix));
					csstrnzcat(indented_line_prefix, "\t", sizeof(indented_line_prefix));

					tag_field_set const *field_set = group->header_block_definition->current_field_set;
					tag_field const *fields = field_set->field_ptr;
					void const *address = tag_index != NONE ? tag_get(group_tag, tag_index) : NULL;

					export_fields(output, indented_line_prefix, fields, address, tag_index);
					output->printf("%s</tag>\r\n", indent);
					tag_unload(tag_index);

					if (renamed)
					{
						file_set_writeable(&temp_file, true);
						file_rename(&temp_file, rename_back_filename);
					}
				}
			}
		}
	}
	else
	{
		wprintf(c_string_resource(2864).c_str());
	}
}
