/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/tag_information.h"
#include "math/color_math.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "edit_grid_field_renderer.cpp"

enum
{
	COLOR_BUTTON_WIDTH = 16
};

/* ---------- prototypes */

/* ---------- code */

bool should_edit_cell_as_custom(long row, long column, field_information* field, void* data, CRect const& cell_rect, CPoint point)
{
	unsigned long render_flags = field->get_field_render_flags(NULL, NULL);
	bool custom;

	switch (field->field->type)
	{
		case _field_rgb_color:
		case _field_argb_color:
		case _field_real_rgb_color:
		case _field_real_argb_color:
		case _field_real_hsv_color:
		case _field_real_ahsv_color:
		{
			CRect button_rect(cell_rect);

			if (!TEST_FLAG(render_flags, _field_render_color_name_bit))
			{
				button_rect.left = button_rect.right - COLOR_BUTTON_WIDTH;

				switch (field->field->type)
				{
					case _field_argb_color:
					case _field_real_argb_color:
					case _field_real_ahsv_color:
						button_rect.top += button_rect.Height() / 4;
						break;
				}
			}
			else
			{
				button_rect.left += button_rect.Width() / 2;
			}

			custom = button_rect.PtInRect(point) != FALSE;
			break;
		}

		default:
			custom = point.x - cell_rect.left > cell_rect.Width() - cell_rect.Height();
			break;
	}

	return custom;
}

static void render_flag_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state)
{
	CString flags_string;
	CRect render_rect(cell_rect);
	enum_definition const* definition = (enum_definition const*)field->field->definition;
	long button_size = cell_rect.Height() / MAX(definition->count, 1);

	for (long bit = 0; bit < definition->count; ++bit)
	{
		CRect flag_rect(CPoint(render_rect.left, render_rect.top + bit * button_size + 1), CSize(button_size - 1, button_size - 1));
		bool set;

		switch (field->field->type)
		{
			case _field_long_flags:
				set = TEST_FLAG(*(unsigned long*)data, bit);
				break;

			case _field_word_flags:
				set = TEST_FLAG(*(unsigned short*)data, bit);
				break;

			case _field_byte_flags:
				set = TEST_FLAG(*(unsigned char*)data, bit);
				break;

			default:
				match_unreachable(THIS_FILE, 277);
				break;
		}

		dc->DrawFrameControl(flag_rect, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (set ? DFCS_CHECKED : 0));

		if (definition->strings[bit])
		{
			char parsed_string[260];

			field->unpack_name_field(parsed_string, definition->strings[bit], sizeof(parsed_string), NONE);
			flags_string += parsed_string;
		}

		if (bit < definition->count - 1)
		{
			flags_string += "\n";
		}
	}

	render_rect.left += button_size + 2;
	dc->DrawText(flags_string, -1, render_rect, DT_PATH_ELLIPSIS);
}

void render_cell_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state)
{
	unsigned long render_flags = field->get_field_render_flags(data, ui_state->get_cell_data(row, column, _field_address_type_0));

	if (ui_state->is_cell_read_only(row, column))
	{
		render_flags |= FLAG(_field_render_read_only_bit);
	}
	else
	{
		render_flags &= ~FLAG(_field_render_read_only_bit);
	}

	if (TEST_FLAG(render_flags, _field_render_highlight_bit))
	{
		dc->SetTextColor(GetSysColor(COLOR_HOTLIGHT));
	}

	switch (field->field->type)
	{
		case _field_long_flags:
		case _field_word_flags:
		case _field_byte_flags:
			render_flag_data(dc, cell_rect, row, column, field, data, ui_state);
			break;

		case _field_explanation:
		{
			CRect render_rect(cell_rect);
			CString str;

			str = (char const*)field->field->definition;
			dc->DrawText(str, -1, render_rect, 0);
			break;
		}

		default:
		{
			CRect render_rect(cell_rect);
			CString str;

			if (data)
			{
				switch (field->field->type)
				{
					case _field_rgb_color:
					case _field_argb_color:
					case _field_real_rgb_color:
					case _field_real_argb_color:
					case _field_real_hsv_color:
					case _field_real_ahsv_color:
					{
						CRect button_rect(render_rect);

						if (!TEST_FLAG(render_flags, _field_render_color_name_bit))
						{
							button_rect.left = button_rect.right - COLOR_BUTTON_WIDTH;
							render_rect.right -= COLOR_BUTTON_WIDTH;

							switch (field->field->type)
							{
								case _field_argb_color:
								case _field_real_argb_color:
								case _field_real_ahsv_color:
									button_rect.top += button_rect.Height() / 4;
									break;
							}
						}
						else
						{
							button_rect.left += button_rect.Width() / 2;
							render_rect.right = button_rect.left;
							dc->DrawText("RGB ", render_rect, DT_RIGHT);
						}

						dc->DrawFrameControl(button_rect, DFC_BUTTON, DFCS_BUTTONPUSH);
						button_rect.DeflateRect(2, 2);

						if (!TEST_FLAG(render_flags, _field_render_default_bit))
						{
							real_argb_color field_render;

							tag_field_get_color(field->field, data, &field_render, false);
							dc->FillSolidRect(button_rect, RGB(field_render.red * 255.0f + 0.5f, field_render.green * 255.0f + 0.5f, field_render.blue * 255.0f + 0.5f));
						}
						else
						{
							dc->SelectObject(GetStockObject(BLACK_PEN));
							dc->SelectObject(GetStockObject(NULL_BRUSH));
							dc->Rectangle(button_rect);
						}
						break;
					}

					case _field_enum:
					case _field_short_block_index:
					case _field_short_block_index_custom_search:
					case _field_long_block_index:
					case _field_long_block_index_custom_search:
						if (TEST_FLAG(render_flags, _field_render_read_only_bit))
						{
							break;
						}

					case _field_block:
					{
						CRect button_rect(render_rect);

						button_rect.left = button_rect.right - button_rect.Height();
						render_rect.right -= button_rect.Height();
						dc->DrawFrameControl(button_rect, DFC_SCROLL, DFCS_SCROLLDOWN);
						break;
					}

					case _field_tag_reference:
					{
						CRect button_rect(render_rect);

						button_rect.left = button_rect.right - button_rect.Height();
						render_rect.right -= button_rect.Height();

						if (!TEST_FLAG(render_flags, _field_render_read_only_bit))
						{
							dc->DrawFrameControl(button_rect, DFC_BUTTON, DFCS_BUTTONPUSH);
							dc->DrawText("...", button_rect, DT_CENTER | DT_VCENTER);
						}

						if (!reference_is_valid((tag_reference const*)data))
						{
							dc->SetTextColor(RGB(255, 0, 0));
						}
						break;
					}
				}
			}

			if (!(render_flags & (FLAG(_field_render_default_bit) | FLAG(_field_render_color_name_bit))))
			{
				if (data)
				{
					ui_state->format_cell_data(row, column, str, false, '\n');
				}
				else
				{
					str = "nil";
				}

				dc->DrawText(str, -1, render_rect, DT_PATH_ELLIPSIS);
			}
			break;
		}
	}
}
