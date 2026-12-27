/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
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

#include <atlbase.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\tag_block_format_element.cpp"
#else
#define THIS_FILE "..\\h2sapien\\tag_block_format_element.cpp"
#endif

#define RADIANS_TO_DEGREES 57.29578f
#define DEGREES_TO_RADIANS 0.017453292f

/* ---------- prototypes */

/* in tag_files/tag_groups.cpp */

/* ---------- globals */

std::map<tag_block_definition const *, block_name_field_data> block_element_formatter::block_name_map;

/* ---------- code */

wchar_t *format_field_name_with_block_reference(long tag_index, tag_field const *field, void const *data, void const *parent_element, tag_block const *parent_block, wchar_t *buffer, long buffer_size, bool verbose, wchar_t separator)
{
	field_formatter formatter(tag_index, field, data, parent_element, buffer, buffer_size, separator, verbose);

	return formatter.format_with_block_reference(parent_block);
}

block_element_formatter::t_block_name_map::iterator block_element_formatter::retrieve_block_name_field(tag_block_definition const *definition, t_block_name_map &map)
{
	match_line_base(182);
	t_block_name_map::iterator iter = map.find(definition);

	if (iter == block_name_map.end())
	{
		block_name_field_data block_name;
		tag_field_scan_state name_scan;

		tag_field_scan_state_new(&name_scan, definition->current_field_set->field_ptr, NULL);
		tag_field_scan_state_add_all_field_types(&name_scan);

		while (tag_field_scan(&name_scan))
		{
			if (name_scan.field->name && wcsrchr(c_string_resource(name_scan.field->name).c_str(), L'^'))
			{
				block_name.field = name_scan.field;
				block_name.offset = name_scan.next_offset - name_scan.size;

				std::pair<t_block_name_map::iterator, bool> insert_retval = map.insert(std::make_pair(definition, block_name));

				match_assert(THIS_FILE, __LINE__Var + 20, insert_retval.second);
				iter = insert_retval.first;
				break;
			}
		}
	}

	return iter;
}

wchar_t *block_element_formatter::format(void)
{
	wchar_t *result = NULL;
	t_block_name_map::iterator name_iter = retrieve_block_name_field(block->definition, block_name_map);

	if (name_iter != block_name_map.end())
	{
		void const *element = tag_block_get_element(block, element_index);

		result = format_field_name_with_block_reference(tag_index, name_iter->second.field, (byte const *)element + name_iter->second.offset, element, block, buffer, buffer_size, false, L',');
	}

	return result;
}

wchar_t *format_block_element_name(long tag_index, tag_block const *block, long element_index, wchar_t *buffer, long buffer_size)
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
		csstrnzcpy(buffer, c_string_resource(21).c_str(), buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, c_string_resource(582).c_str(), buffer_size);
	}

	return buffer;
}

wchar_t *field_formatter::format(void)
{
	match_line_base(214);

	if (data)
	{
		real scale = 1.0f;

		switch (field->type)
		{
			case _field_string:
			case _field_long_string:
				csstrnzcpy(buffer, c_string_converter((char const *)data).get_wide(), buffer_size);
				break;
			case _field_string_id:
			{
				char temp_string_buffer[128];

				string_id_get_string(*(string_id const *)data, temp_string_buffer);
				csstrnzcpy(buffer, c_string_converter(temp_string_buffer).get_wide(), buffer_size);
				break;
			}
			case _field_old_string_id:
			{
				char temp_string_buffer[128];

				string_id_get_string(((c_old_string_id const *)data)->m_id, temp_string_buffer);
				csstrnzcpy(buffer, c_string_converter(temp_string_buffer).get_wide(), buffer_size);
				break;
			}
			case _field_char_integer:
				csnzprintf(buffer, buffer_size, L"%d", *(char const *)data);
				break;
			case _field_byte_flags:
			case _field_byte_block_flags:
				csnzprintf(buffer, buffer_size, L"%d", *(byte const *)data);
				break;
			case _field_short_integer:
			case _field_word_flags:
			case _field_word_block_flags:
				csnzprintf(buffer, buffer_size, L"%d", *(short const *)data);
				break;
			case _field_long_integer:
			case _field_long_flags:
			case _field_long_block_flags:
			case _field_rgb_color:
			case _field_argb_color:
				csnzprintf(buffer, buffer_size, L"%d", *(long const *)data);
				break;
			case _field_angle:
				scale = RADIANS_TO_DEGREES;
			case _field_real:
				csnzprintf(buffer, buffer_size, L"%.6g", *(real const *)data * scale);
				break;
			case _field_real_bounds:
				csnzprintf(buffer, buffer_size, L"%.6g%c%.6g", tag_field_get_real(field, data, 0), separator, tag_field_get_real(field, data, 1));
				break;
			case _field_real_fraction:
				csnzprintf(buffer, buffer_size, L"%.6g", *(real const *)data * scale);
				break;
			case _field_tag:
			{
				char *ascii_string = new char[buffer_size];

				match_assert(THIS_FILE, __LINE__Var + 63, ascii_string);
				tag_to_string(*(unsigned long const *)data, ascii_string);
				csstrnzcpy(buffer, c_string_converter(ascii_string).get_wide(), buffer_size);
				delete[] ascii_string;
				break;
			}
			case _field_char_enum:
			case _field_enum:
			case _field_long_enum:
			{
				long value = tag_field_get_enum(field, data);
				enum_definition const *definition = (enum_definition const *)field->definition;

				if (definition && PIN(value, 0, definition->count - 1) == value)
				{
					csstrnzcpy(buffer, c_string_resource(definition->strings[value]).c_str(), buffer_size);
				}
				else
				{
					csstrnzcpy(buffer, L" ", buffer_size);
				}
				break;
			}
			case _field_point2d:
			case _field_short_integer_bounds:
			{
				short const *value = (short const *)data;

				csnzprintf(buffer, buffer_size, L"%d%c%d", value[0], separator, value[1]);
				break;
			}
			case _field_rectangle2d:
			{
				short const *value = (short const *)data;

				csnzprintf(buffer, buffer_size, L"%d%c%d%c%d%c%d", value[0], separator, value[1], separator, value[2], separator, value[3]);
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

				csnzprintf(buffer, buffer_size, L"%.6g%c%.6g", value[0] * scale, separator, value[1] * scale);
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

				csnzprintf(buffer, buffer_size, L"%.6g%c%.6g%c%.6g", value[0] * scale, separator, value[1] * scale, separator, value[2] * scale);
				break;
			}
			case _field_real_quaternion:
			case _field_real_plane3d:
			case _field_real_argb_color:
			case _field_real_ahsv_color:
			{
				real const *value = (real const *)data;

				csnzprintf(buffer, buffer_size, L"%.6g%c%.6g%c%.6g%c%.6g", value[0], separator, value[1], separator, value[2], separator, value[3]);
				break;
			}
			case _field_tag_reference:
				if (verbose)
				{
					char tag_string[5];

					csnzprintf(buffer, buffer_size, L"%s%c%s", ((tag_reference const *)data)->name, separator, tag_to_string(((tag_reference const *)data)->group_tag, tag_string));
				}
				else
				{
					c_string_converter str(tag_name_strip_path(((tag_reference const *)data)->name));

					csstrnzcpy(buffer, str.get_wide(), buffer_size);
				}
				break;
			case _field_block:
				if (verbose)
				{
					csnzprintf(buffer, buffer_size, L"%s%c%d", ((tag_block const *)data)->definition->name, separator, ((tag_block const *)data)->count);
				}
				else
				{
					csnzprintf(buffer, buffer_size, L"%d", ((tag_block const *)data)->count);
				}
				break;
			case _field_data:
			{
				tag_data const *value = (tag_data const *)data;

				if (verbose && value->offset_from_base_address != NONE)
				{
					unsigned long checksum;

					crc_new(&checksum);
					crc_checksum_buffer(&checksum, tag_data_get_address(value), value->size);
					csnzprintf(buffer, buffer_size, c_string_resource(4704).c_str(), checksum);
				}
				else
				{
					csnzprintf(buffer, buffer_size, L"%d", value->size);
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

				wchar_t *block_element_name = format_block_element_name(tag_index, block, block_index, buffer, buffer_size);

				if (!block_element_name)
				{
					csstrnzcpy(buffer, (block_index == NONE ? c_string_resource(21) : c_string_resource(582)).c_str(), buffer_size);
				}

				if (verbose)
				{
					csnzappendf(buffer, buffer_size, L"%c%ld", separator, block_index);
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
				csstrnzcpy(buffer, L" ", buffer_size);
				break;
			default:
				match_unreachable(THIS_FILE, __LINE__Var + 213);
		}
	}
	else if (field->type != _field_explanation)
	{
		csstrnzcpy(buffer, L" ", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, L"", buffer_size);
	}

	return buffer;
}

wchar_t *field_formatter::format_with_block_reference(tag_block const *parent_block)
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

				wchar_t *block_element_name = format_block_element_name(tag_index, block, block_index, buffer, buffer_size);

				if (!block_element_name)
				{
					csstrnzcpy(buffer, (block_index == NONE ? c_string_resource(21) : c_string_resource(582)).c_str(), buffer_size);
				}

				if (verbose)
				{
					csnzappendf(buffer, buffer_size, L"%c%ld", separator, block_index);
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
		csstrnzcpy(buffer, L" ", buffer_size);
	}
	else
	{
		csstrnzcpy(buffer, L"", buffer_size);
	}

	return buffer;
}

wchar_t *format_field_name(long tag_index, tag_field const *field, void const *data, void const *parent_element, wchar_t *buffer, long buffer_size, bool verbose, wchar_t separator)
{
	field_formatter formatter(tag_index, field, data, parent_element, buffer, buffer_size, separator, verbose);

	return formatter.format();
}

void parse_field(tag_field const *field, file_parser *parser, void *address)
{
	match_line_base(504);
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
			bool found = false;

			parser->get_string(enum_string, sizeof(enum_string), '\t');

			for (value = 0; value < ((enum_definition const *)field->definition)->count; value++)
			{
				if (!strcmp(c_string_converter(c_string_resource(strings[value]).c_str()).get_utf8(), enum_string))
				{
					found = true;
					break;
				}
			}

			if (found)
			{
				tag_field_set_enum(field, address, value);
			}
			else
			{
				parser->error = true;
			}
			break;
		}
		case _field_point2d:
		case _field_short_integer_bounds:
		{
			short *value = (short *)address;

			parser->get_short_integer(&value[0], ',');
			parser->get_short_integer(&value[1], '\t');
			break;
		}
		case _field_rectangle2d:
		{
			short *value = (short *)address;

			parser->get_short_integer(&value[0], ',');
			parser->get_short_integer(&value[1], ',');
			parser->get_short_integer(&value[2], ',');
			parser->get_short_integer(&value[3], '\t');
			break;
		}
		case _field_real_euler_angles2d:
		case _field_angle_bounds:
			scale = DEGREES_TO_RADIANS;
		case _field_real_point2d:
		case _field_real_vector2d:
		case _field_real_fraction_bounds:
		{
			real *value = (real *)address;

			parser->get_real(&value[0], ',');
			parser->get_real(&value[1], '\t');

			if (scale != 0.0f)
			{
				value[0] *= scale;
				value[1] *= scale;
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
			real *value = (real *)address;

			parser->get_real(&value[0], ',');
			parser->get_real(&value[1], ',');
			parser->get_real(&value[2], '\t');

			if (scale != 0.0f)
			{
				value[0] *= scale;
				value[1] *= scale;
				value[2] *= scale;
			}
			break;
		}
		case _field_real_quaternion:
		case _field_real_plane3d:
		case _field_real_argb_color:
		case _field_real_ahsv_color:
		{
			real *value = (real *)address;

			parser->get_real(&value[0], ',');
			parser->get_real(&value[1], ',');
			parser->get_real(&value[2], ',');
			parser->get_real(&value[3], '\t');
			break;
		}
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
		break;
		case _field_block:
		{
			char header_text[32];

			parser->get_string(header_text, sizeof(header_text), ',');

			if (!strcmp(header_text, ((tag_block *)address)->definition->name))
			{
				long new_count;

				parser->get_long_integer(&new_count, '\t');
				tag_block_resize((tag_block *)address, new_count);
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
			long block_index = NONE;
			char dummy_string[256];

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
			match_halt(THIS_FILE, __LINE__Var + 251);
	}
}
