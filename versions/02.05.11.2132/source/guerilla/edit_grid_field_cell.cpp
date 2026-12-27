/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/edit_grid_field_cell.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_FLAGS_PER_FIELD = 32
};

/* ---------- code */

long edit_grid_get_cell_height(CGridCtrl& grid, field_information* field, CGridDefaultCell& default_cell)
{
	if (!TEST_FLAG(field->get_field_render_flags(NULL, NULL), _field_render_color_name_bit))
	{
		switch (field->field->type)
		{
		case _field_long_flags:
		case _field_word_flags:
		case _field_byte_flags:
		{
			const flags_definition* flags = static_cast<const flags_definition*>(field->field->definition);
			char text[MAXIMUM_FLAGS_PER_FIELD + 1] = "0";

			if (flags->count > 0)
			{
				memset(text + 1, '\n', flags->count - 1);
			}

			text[MAX(flags->count, 1)] = '\0';

			return default_cell.GetTextExtent(0, 0, text).cy;
		}
		case _field_point2d:
		case _field_real_point2d:
		case _field_real_vector2d:
		case _field_real_euler_angles2d:
		case _field_short_integer_bounds:
		case _field_angle_bounds:
		case _field_real_bounds:
		case _field_real_fraction_bounds:
			return default_cell.GetTextExtent(0, 0, "a\nb").cy;
		case _field_rgb_color:
		case _field_real_point3d:
		case _field_real_vector3d:
		case _field_real_euler_angles3d:
		case _field_real_plane2d:
		case _field_real_rgb_color:
		case _field_real_hsv_color:
			return default_cell.GetTextExtent(0, 0, "a\nb\nc").cy;
		case _field_rectangle2d:
		case _field_argb_color:
		case _field_real_quaternion:
		case _field_real_plane3d:
		case _field_real_argb_color:
		case _field_real_ahsv_color:
			return default_cell.GetTextExtent(0, 0, "a\nb\nc\nd").cy;
		case _field_explanation:
		{
			CString text;
			CRect grid_window_rect;

			text.Format("%s%s%s",
				field->field->name,
				field->field->definition && strlen(static_cast<const char*>(field->field->definition)) > 0 ? "\n\n" : "",
				field->field->definition ? static_cast<const char*>(field->field->definition) : "");
			grid.GetClientRect(&grid_window_rect);

			return default_cell.GetTextExtent(0, 0, text, &grid_window_rect).cy;
		}
		default:
			return default_cell.GetTextExtent(0, 0, "0").cy;
		}
	}
	else
	{
		return default_cell.GetTextExtent(0, 0, "0").cy;
	}
}
