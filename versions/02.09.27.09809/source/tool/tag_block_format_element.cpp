/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/tag_block_format_element.h"
#include "cseries/cseries_platform.h"
#include "cseries/cseries_windows.h"
#include "guerilla/tag_function_information_handler.h"
#include "guerilla/tag_utilities.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/string_ids.h"
#include "toolbox/file_parser.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE ".\\tag_block_format_element.cpp"
#else
#define THIS_FILE "\\halo2\\source\\sapien\\tag_block_format_element.cpp"
#endif

#define RADIANS_TO_DEGREES 57.29578f
#define DEGREES_TO_RADIANS 0.017453292f

/* ---------- prototypes */

/* in tag_files/tag_groups.cpp */

/* ---------- globals */

std::map<tag_block_definition const *, block_name_field_data> block_element_formatter::block_name_map;

/* ---------- code */

char *format_field_name_with_block_reference(long tag_index, tag_field const *field, void const *data, void const *parent_element, tag_block const *parent_block, char *buffer, long buffer_size, bool verbose, char separator)
{
	field_formatter formatter(tag_index, field, data, parent_element, buffer, buffer_size, verbose, separator);

	return formatter.format_with_block_reference(parent_block);
}

block_element_formatter::t_block_name_map::iterator block_element_formatter::retrieve_block_name_field(tag_block_definition const *definition, t_block_name_map &map)
{
	t_block_name_map::iterator iter = map.find(definition);

	if (iter == block_name_map.end())
	{
		tag_field_scan_state name_scan;

		tag_field_scan_state_new(&name_scan, definition->current_field_set->field_ptr, NULL);
		tag_field_scan_state_add_all_field_types(&name_scan);

		while (tag_field_scan(&name_scan))
		{
			if (name_scan.field->name && strrchr(name_scan.field->name, '^'))
			{
				block_name_field_data block_name;

				block_name.field = name_scan.field;
				block_name.offset = name_scan.next_offset - name_scan.size;

				std::pair<t_block_name_map::iterator, bool> insert_retval = map.insert(t_block_name_map::value_type(definition, block_name));

				match_assert(THIS_FILE, 199, insert_retval.second);
				iter = insert_retval.first;
				break;
			}
		}
	}

	return iter;
}

char *block_element_formatter::format(void)
{
	char *result = NULL;
	t_block_name_map::iterator name_iter = retrieve_block_name_field(block->definition, block_name_map);

	if (name_iter != block_name_map.end())
	{
		void const *element = tag_block_get_element(block, element_index);

		result = format_field_name_with_block_reference(tag_index, name_iter->second.field, (byte const *)element + name_iter->second.offset, element, block, buffer, buffer_size, false, ',');
	}

	return result;
}

char *format_block_element_name(long tag_index, tag_block const *block, long element_index, char *buffer, long buffer_size)
{
	if (block && element_index >= 0 && element_index < block->count)
	{
		if (block->definition->format_block)
		{
			block->definition->format_block(tag_index, (tag_block *)block, element_index, buffer, buffer_size);
		}
		else
		{
			block_element_formatter formatter(tag_index, block, element_index, buffer, buffer_size);

			if (!formatter.format())
			{
				format_tag_block_element(tag_index, (tag_block *)block, element_index, buffer, buffer_size);
			}
		}
	}
	else if (element_index == NONE)
	{
		csstrnzcpy(buffer, "NONE", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, "BAD", buffer_size);
	}

	return buffer;
}

char *field_formatter::format(void)
{
	if (data)
	{
		real scale = 1.0f;

		switch (field->type)
		{
			case _field_string:
			case _field_long_string:
				csstrnzcpy(buffer, (char const *)data, buffer_size);
				break;
			case _field_string_id:
			{
				char temp_string_buffer[128];

				string_id_get_string(*(string_id const *)data, temp_string_buffer);
				csstrnzcpy(buffer, temp_string_buffer, buffer_size);
				break;
			}
			case _field_old_string_id:
			{
				char temp_string_buffer[128];

				string_id_get_string(((c_old_string_id const *)data)->m_id, temp_string_buffer);
				csstrnzcpy(buffer, temp_string_buffer, buffer_size);
				break;
			}
			case _field_char_integer:
				csnzprintf(buffer, buffer_size, "%d", *(char const *)data);
				break;
			case _field_byte_flags:
			case _field_byte_block_flags:
				csnzprintf(buffer, buffer_size, "%d", *(byte const *)data);
				break;
			case _field_short_integer:
			case _field_word_flags:
			case _field_word_block_flags:
				csnzprintf(buffer, buffer_size, "%d", *(short const *)data);
				break;
			case _field_long_integer:
			case _field_long_flags:
			case _field_long_block_flags:
			case _field_rgb_color:
			case _field_argb_color:
				csnzprintf(buffer, buffer_size, "%d", *(long const *)data);
				break;
			case _field_angle:
				scale = RADIANS_TO_DEGREES;
			case _field_real:
				csnzprintf(buffer, buffer_size, "%.6g", scale * *(real const *)data);
				break;
			case _field_real_bounds:
				csnzprintf(buffer, buffer_size, "%.6g%c%.6g", tag_field_get_real(field, data, 0), separator, tag_field_get_real(field, data, 1));
				break;
			case _field_real_fraction:
				csnzprintf(buffer, buffer_size, "%.6g", *(real const *)data);
				break;
			case _field_tag:
				tag_to_string(*(unsigned long const *)data, buffer);
				break;
			case _field_char_enum:
			case _field_enum:
			case _field_long_enum:
			{
				long value = tag_field_get_enum(field, data);
				enum_definition const *definition = (enum_definition const *)field->definition;

				if (definition && PIN(value, 0, definition->count - 1) == value)
				{
					csstrnzcpy(buffer, definition->strings[value], buffer_size);
				}
				else
				{
					csstrnzcpy(buffer, " ", buffer_size);
				}
				break;
			}
			case _field_point2d:
			case _field_short_integer_bounds:
			{
				short const *value = (short const *)data;

				csnzprintf(buffer, buffer_size, "%d%c%d", value[0], separator, value[1]);
				break;
			}
			case _field_rectangle2d:
			{
				short const *value = (short const *)data;

				csnzprintf(buffer, buffer_size, "%d%c%d%c%d%c%d", value[0], separator, value[1], separator, value[2], separator, value[3]);
				break;
			}
			case _field_real_euler_angles2d:
			case _field_angle_bounds:
				scale = RADIANS_TO_DEGREES;
			case _field_real_point2d:
			case _field_real_vector2d:
			case _field_real_fraction_bounds:
			{
				real const *value = (real const *)data;

				csnzprintf(buffer, buffer_size, "%.6g%c%.6g", scale * value[0], separator, scale * value[1]);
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
				real const *value = (real const *)data;

				csnzprintf(buffer, buffer_size, "%.6g%c%.6g%c%.6g", scale * value[0], separator, scale * value[1], separator, scale * value[2]);
				break;
			}
			case _field_real_quaternion:
			case _field_real_plane3d:
			case _field_real_argb_color:
			case _field_real_ahsv_color:
			{
				real const *value = (real const *)data;

				csnzprintf(buffer, buffer_size, "%.6g%c%.6g%c%.6g%c%.6g", value[0], separator, value[1], separator, value[2], separator, value[3]);
				break;
			}
			case _field_tag_reference:
				if (verbose)
				{
					char tag_string[5];

					csnzprintf(buffer, buffer_size, "%s%c%s", ((tag_reference const *)data)->name, separator, tag_to_string(((tag_reference const *)data)->group_tag, tag_string));
				}
				else
				{
					char const *name = tag_name_strip_path(((tag_reference const *)data)->name);

					csstrnzcpy(buffer, name, buffer_size);
				}
				break;
			case _field_block:
				if (verbose)
				{
					csnzprintf(buffer, buffer_size, "%s%c%d", ((tag_block const *)data)->definition->name, separator, ((tag_block const *)data)->count);
				}
				else
				{
					csnzprintf(buffer, buffer_size, "%d", ((tag_block const *)data)->count);
				}
				break;
			case _field_data:
			{
				tag_data const *value = (tag_data const *)data;

				if (verbose && value->address)
				{
					unsigned long checksum;

					crc_new(&checksum);
					crc_checksum_buffer(&checksum, value->address, value->size);
					csnzprintf(buffer, buffer_size, "checksum: %x", checksum);
				}
				else
				{
					csnzprintf(buffer, buffer_size, "%d", value->size);
				}
				break;
			}
			case _field_char_block_index:
			case _field_char_block_index_custom_search:
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
			{
				tag_block *block = tag_block_index_resolve(tag_index, field, data, parent_element);
				long block_index = tag_field_get_block_index(field, data);

				if (!format_block_element_name(tag_index, block, block_index, buffer, buffer_size))
				{
					csstrnzcpy(buffer, block_index == NONE ? "NONE" : "BAD", buffer_size);
				}

				if (verbose)
				{
					csnzappendf(buffer, buffer_size, "%c%ld", separator, block_index);
				}
				break;
			}
			case _field_vertex_buffer:
			case _field_array_start:
			case _field_array_end:
			case _field_pad:
			case _field_useless_pad:
			case _field_skip:
			case _field_explanation:
			case _field_custom:
				csstrnzcpy(buffer, " ", buffer_size);
				break;
			default:
				match_unreachable(THIS_FILE, 426);
		}
	}
	else if (field->type != _field_explanation)
	{
		csstrnzcpy(buffer, " ", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, "", buffer_size);
	}

	return buffer;
}

char *field_formatter::format_with_block_reference(tag_block const *parent_block)
{
	if (data)
	{
		switch (field->type)
		{
			case _field_char_block_index:
			case _field_char_block_index_custom_search:
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
			{
				tag_block *block = tag_block_index_resolve_with_reference(tag_index, field, data, parent_element, (tag_block *)parent_block);
				long block_index = tag_field_get_block_index(field, data);

				if (!format_block_element_name(tag_index, block, block_index, buffer, buffer_size))
				{
					csstrnzcpy(buffer, block_index == NONE ? "NONE" : "BAD", buffer_size);
				}

				if (verbose)
				{
					csnzappendf(buffer, buffer_size, "%c%ld", separator, block_index);
				}
				break;
			}
			default:
				buffer = format();
				break;
		}
	}
	else if (field->type != _field_explanation)
	{
		csstrnzcpy(buffer, " ", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, "", buffer_size);
	}

	return buffer;
}

char *format_field_name(long tag_index, tag_field const *field, void const *data, void const *parent_element, char *buffer, long buffer_size, bool verbose, char separator)
{
	field_formatter formatter(tag_index, field, data, parent_element, buffer, buffer_size, verbose, separator);

	return formatter.format();
}

void parse_field(tag_field const *field, file_parser *parser, void *address)
{
	c_field_information_handler *handler = c_field_information_handler::find_handler(field);

	if (handler)
	{
		handler->parse(field, parser, address);
		return;
	}

	/* angles are written in degrees */
	real scale = 0.0f;

	switch (field->type)
	{
		case _field_string:
			parser->get_string((char *)address, 32, '\t');
			break;
		case _field_long_string:
			parser->get_string((char *)address, 256, '\t');
			break;
		case _field_string_id:
		case _field_old_string_id:
		{
			char temp_string[128];

			parser->get_string(temp_string, sizeof(temp_string), '\t');
			*(string_id *)address = string_id_new(temp_string);
			break;
		}
		case _field_char_integer:
		case _field_byte_flags:
		case _field_byte_block_flags:
			parser->get_char_integer((char *)address, '\t');
			break;
		case _field_short_integer:
		case _field_word_flags:
		case _field_word_block_flags:
			parser->get_short_integer((short *)address, '\t');
			break;
		case _field_long_integer:
		case _field_long_flags:
		case _field_rgb_color:
		case _field_argb_color:
		case _field_long_block_flags:
			parser->get_long_integer((long *)address, '\t');
			break;
		case _field_real:
		{
			real temp_real;

			parser->get_real(&temp_real, '\t');
			tag_field_set_real(field, address, 0, temp_real);
			break;
		}
		case _field_real_bounds:
		{
			real lower_bound;
			real upper_bound;

			parser->get_real(&lower_bound, ',');
			parser->get_real(&upper_bound, '\t');
			tag_field_set_real(field, address, 0, lower_bound);
			tag_field_set_real(field, address, 1, upper_bound);
			break;
		}
		case _field_angle:
			scale = DEGREES_TO_RADIANS;
		case _field_real_fraction:
			parser->get_real((real *)address, '\t');

			if (scale != 0.0f)
			{
				*(real *)address *= scale;
			}
			break;
		case _field_tag:
			parser->get_tag((unsigned long *)address, '\t');
			break;
		case _field_char_enum:
		case _field_enum:
		case _field_long_enum:
		{
			char enum_string[256];
			char const **strings = ((enum_definition const *)field->definition)->strings;
			long value;

			parser->get_string(enum_string, sizeof(enum_string), '\t');

			for (value = 0; value < ((enum_definition const *)field->definition)->count; value++)
			{
				if (!strcmp(strings[value], enum_string))
				{
					tag_field_set_enum(field, address, value);
					return;
				}
			}

			parser->set_error();
			break;
		}
		case _field_point2d:
		case _field_short_integer_bounds:
			parser->get_short_integer(&((short *)address)[0], ',');
			parser->get_short_integer(&((short *)address)[1], '\t');
			break;
		case _field_rectangle2d:
			parser->get_short_integer(&((short *)address)[0], ',');
			parser->get_short_integer(&((short *)address)[1], ',');
			parser->get_short_integer(&((short *)address)[2], ',');
			parser->get_short_integer(&((short *)address)[3], '\t');
			break;
		case _field_real_euler_angles2d:
		case _field_angle_bounds:
			scale = DEGREES_TO_RADIANS;
		case _field_real_point2d:
		case _field_real_vector2d:
		case _field_real_fraction_bounds:
			parser->get_real(&((real *)address)[0], ',');
			parser->get_real(&((real *)address)[1], '\t');

			if (scale != 0.0f)
			{
				((real *)address)[0] *= scale;
				((real *)address)[1] *= scale;
			}
			break;
		case _field_real_euler_angles3d:
			scale = DEGREES_TO_RADIANS;
		case _field_real_point3d:
		case _field_real_vector3d:
		case _field_real_plane2d:
		case _field_real_rgb_color:
		case _field_real_hsv_color:
			parser->get_real(&((real *)address)[0], ',');
			parser->get_real(&((real *)address)[1], ',');
			parser->get_real(&((real *)address)[2], '\t');

			if (scale != 0.0f)
			{
				((real *)address)[0] *= scale;
				((real *)address)[1] *= scale;
				((real *)address)[2] *= scale;
			}
			break;
		case _field_real_quaternion:
		case _field_real_plane3d:
		case _field_real_argb_color:
		case _field_real_ahsv_color:
			parser->get_real(&((real *)address)[0], ',');
			parser->get_real(&((real *)address)[1], ',');
			parser->get_real(&((real *)address)[2], ',');
			parser->get_real(&((real *)address)[3], '\t');
			break;
		case _field_tag_reference:
		{
			tag_reference_definition const *definition = (tag_reference_definition const *)field->definition;
			char name[256];
			unsigned long group_tag;

			parser->get_string(name, sizeof(name), ',');
			parser->get_tag(&group_tag, '\t');

			if (tag_valid_for_tag_reference(definition, group_tag))
			{
				tag_reference_set((tag_reference *)address, group_tag, name);
			}
			break;
		}
		case _field_block:
		{
			tag_block *block = (tag_block *)address;
			char header_text[32];

			parser->get_string(header_text, sizeof(header_text), ',');

			if (!strcmp(header_text, block->definition->name))
			{
				long new_count;

				parser->get_long_integer(&new_count, '\t');
				tag_block_resize(block, new_count);
			}
			break;
		}
		case _field_data:
		{
			long dummy_long;

			parser->get_long_integer(&dummy_long, '\t');
			break;
		}
		case _field_char_block_index:
		case _field_char_block_index_custom_search:
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
		{
			char dummy_string[256];
			long block_index = NONE;

			parser->get_string(dummy_string, sizeof(dummy_string), ',');
			parser->get_long_integer(&block_index, '\t');
			tag_field_set_block_index(field, address, block_index);
			break;
		}
		case _field_vertex_buffer:
		case _field_array_start:
		case _field_array_end:
		case _field_pad:
		case _field_useless_pad:
		case _field_skip:
		case _field_explanation:
		case _field_custom:
		{
			char dummy_string[256];

			parser->get_string(dummy_string, sizeof(dummy_string), '\t');
			break;
		}
		default:
			match_halt(THIS_FILE, 754);
	}
}
