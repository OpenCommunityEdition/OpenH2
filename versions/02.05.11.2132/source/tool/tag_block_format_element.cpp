/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/tag_block_format_element.h"
#include "cseries/cseries_platform.h"
#include "math/real_math.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

/* the file belongs to the project of sapien, whose compiler got no path */
#ifdef SAPIEN_BUILD
#define THIS_FILE "tag_block_format_element.cpp"
#else
#define THIS_FILE "\\prophets\\source\\sapien\\tag_block_format_element.cpp"
#endif

#define RADIANS_TO_DEGREES 57.29578f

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
				block_name.offset = name_scan.offset - name_scan.size;

				std::pair<t_block_name_map::iterator, bool> insert_retval = map.insert(t_block_name_map::value_type(definition, block_name));

				match_assert(THIS_FILE, 195, insert_retval.second);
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
	if (!block || element_index < 0 || element_index >= block->count)
	{
		return NULL;
	}

	char string[256];

	if (block->definition->format_block)
	{
		block->definition->format_block(tag_index, (tag_block *)block, element_index, string);
		csstrnzcpy(buffer, string, buffer_size);
		return buffer;
	}

	block_element_formatter formatter(tag_index, block, element_index, buffer, buffer_size);

	if (!formatter.format())
	{
		format_tag_block_element(tag_index, (tag_block *)block, element_index, string);
		csstrnzcpy(buffer, string, buffer_size);
	}

	return buffer;
}

char *field_formatter::format(void)
{
	match_assert(THIS_FILE, 208, data);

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
		case _field_byte_flags:
			_snprintf(buffer, buffer_size, "%d", *(byte const *)data);
			break;
		case _field_short_integer:
		case _field_word_flags:
			_snprintf(buffer, buffer_size, "%d", *(short const *)data);
			break;
		case _field_long_integer:
		case _field_long_flags:
		case _field_rgb_color:
		case _field_argb_color:
			_snprintf(buffer, buffer_size, "%d", *(long const *)data);
			break;
		case _field_angle:
		case _field_real:
			_snprintf(buffer, buffer_size, "%.2f", tag_field_get_real(field, data, 0, false));
			break;
		case _field_real_bounds:
			_snprintf(buffer, buffer_size, "%.2f%c%.2f", tag_field_get_real(field, data, 0, false), separator, tag_field_get_real(field, data, 1, false));
			break;
		case _field_real_fraction:
			_snprintf(buffer, buffer_size, "%.2f", *(real const *)data);
			break;
		case _field_tag:
			tag_to_string(*(unsigned long const *)data, buffer);
			break;
		case _field_enum:
			csstrnzcpy(buffer, ((enum_definition const *)field->definition)->strings[*(short const *)data], buffer_size);
			break;
		case _field_point2d:
		case _field_short_integer_bounds:
			_snprintf(buffer, buffer_size, "%d%c%d", ((short const *)data)[0], separator, ((short const *)data)[1]);
			break;
		case _field_rectangle2d:
			_snprintf(buffer, buffer_size, "%d%c%d%c%d%c%d", ((short const *)data)[0], separator, ((short const *)data)[1], separator, ((short const *)data)[2], separator, ((short const *)data)[3]);
			break;
		case _field_real_euler_angles2d:
		case _field_angle_bounds:
			scale = RADIANS_TO_DEGREES;
		case _field_real_point2d:
		case _field_real_vector2d:
		case _field_real_fraction_bounds:
			_snprintf(buffer, buffer_size, "%.2f%c%.2f", scale * ((real const *)data)[0], separator, scale * ((real const *)data)[1]);
			break;
		case _field_real_euler_angles3d:
			scale = RADIANS_TO_DEGREES;
		case _field_real_point3d:
		case _field_real_vector3d:
		case _field_real_plane2d:
		case _field_real_rgb_color:
		case _field_real_hsv_color:
			_snprintf(buffer, buffer_size, "%.2f%c%.2f%c%.2f", scale * ((real const *)data)[0], separator, scale * ((real const *)data)[1], separator, scale * ((real const *)data)[2]);
			break;
		case _field_real_quaternion:
		case _field_real_plane3d:
		case _field_real_argb_color:
		case _field_real_ahsv_color:
			_snprintf(buffer, buffer_size, "%.2f%c%.2f%c%.2f%c%.2f", ((real const *)data)[0], separator, ((real const *)data)[1], separator, ((real const *)data)[2], separator, ((real const *)data)[3]);
			break;
		case _field_tag_reference:
			if (verbose)
			{
				char tag_string[5];

				sprintf(buffer, "%s%c%s", ((tag_reference const *)data)->name, separator, tag_to_string(((tag_reference const *)data)->group_tag, tag_string));
			}
			else
			{
				char const *name = tag_name_strip_path(((tag_reference const *)data)->name);

				lstrcpyn(buffer, name, buffer_size);
			}
			break;
		case _field_block:
			if (verbose)
			{
				/* the original forgets the separator, too */
				_snprintf(buffer, buffer_size, "$$$%c%d", ((tag_block const *)data)->count);
			}
			else
			{
				_snprintf(buffer, buffer_size, "%d", ((tag_block const *)data)->count);
			}
			break;
		case _field_data:
			_snprintf(buffer, buffer_size, "%d", ((tag_data_definition const *)field->definition)->maximum_size);
			break;
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
		{
			tag_block *block = tag_block_index_resolve(tag_index, field, data, parent_element);
			long block_index = field->type == _field_long_block_index ? *(long const *)data : *(short const *)data;

			if (!format_block_element_name(tag_index, block, block_index, buffer, buffer_size))
			{
				strcpy(buffer, block_index == NONE ? "NONE" : "BAD");
			}

			if (verbose)
			{
				char *end = strchr(buffer, '\0');

				sprintf(end, "%c%ld", separator, block_index);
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
			match_unreachable(THIS_FILE, 384);
	}

	return buffer;
}

char *field_formatter::format_with_block_reference(tag_block const *parent_block)
{
	match_assert(THIS_FILE, 392, data);

	switch (field->type)
	{
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
		{
			tag_block *block = tag_block_index_resolve_with_reference(tag_index, field, data, parent_element, (tag_block *)parent_block);
			long block_index = tag_field_get_block_index(field, data, false);

			if (!format_block_element_name(tag_index, block, block_index, buffer, buffer_size))
			{
				csstrnzcpy(buffer, block_index == NONE ? "NONE" : "BAD", buffer_size);
			}

			if (verbose)
			{
				char *end = strchr(buffer, '\0');

				sprintf(end, "%c%ld", separator, block_index);
			}
			break;
		}
		default:
			buffer = format();
			break;
	}

	return buffer;
}

char *format_field_name(long tag_index, tag_field const *field, void const *data, void const *parent_element, char *buffer, long buffer_size, bool verbose, char separator)
{
	field_formatter formatter(tag_index, field, data, parent_element, buffer, buffer_size, verbose, separator);

	return formatter.format();
}
