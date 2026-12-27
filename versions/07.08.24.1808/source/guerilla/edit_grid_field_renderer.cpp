/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/tag_function_information_handler.h"
#include "guerilla/tag_information.h"
#include "math/color_math.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\edit_grid_field_renderer.cpp"

enum
{
	COLOR_BUTTON_WIDTH = 16
};

/* ---------- prototypes */

static void get_cell_text_rect(CRect const& cell_rect, CRect& text_rect);
static void render_flag_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state);

/* ---------- code */

long get_cell_click_character(edit_grid_ui_state* ui_state, long row, long column, field_information* field, void* data, CRect const& cell_rect, CPoint point, long button)
{
	CRect render_rect;

	get_cell_text_rect(cell_rect, render_rect);

	long character = NONE;
	unsigned long render_flags = field->get_field_render_flags(NULL, NULL);
	c_field_information_handler* handler = c_field_information_handler::find_handler(field->field);

	if (handler)
	{
		character = handler->hit_test(ui_state, row, column, data, render_rect, point, button, render_flags);
	}
	else
	{
		switch (field->field->type)
		{
			case _field_string:
			case _field_long_string:
			case _field_string_id:
			case _field_old_string_id:
				if (field->field->definition)
				{
					if (field->field->id == 'sted')
					{
						character = button == 2 ? 1 : NONE;
					}
					else
					{
						character = point.x - render_rect.left > render_rect.Width() - render_rect.Height() ? button == 2 : NONE;
					}
				}
				break;

			case _field_long_flags:
			case _field_word_flags:
			case _field_byte_flags:
				if (button == 1)
				{
					enum_definition const* definition = (enum_definition const*)field->field->definition;
					long button_size = render_rect.Height() / MAX(definition->count, 1);

					for (long bit = 0; bit < definition->count; ++bit)
					{
						CRect flag_rect(CPoint(render_rect.left, render_rect.top + button_size * bit + 1), CSize(button_size - 1, button_size - 1));

						if (flag_rect.PtInRect(point))
						{
							character = bit;
							break;
						}
					}
				}
				break;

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

				character = button_rect.PtInRect(point) ? button == 2 : NONE;
				break;
			}

			default:
				character = point.x - render_rect.left > render_rect.Width() - render_rect.Height() ? button == 2 : NONE;
				break;
		}
	}

	return character;
}

/* where the grid draws the text of a cell */
static void get_cell_text_rect(CRect const& cell_rect, CRect& text_rect)
{
	text_rect = cell_rect;
	text_rect.left += 9;
	text_rect.InflateRect(0, 0, 0, 1);
	text_rect.InflateRect(1, 0, 1, 1);
	text_rect.DeflateRect(1, 1, 1, 1);
	text_rect.OffsetRect(2, 1);
	text_rect.DeflateRect(0, 0, 2, 1);
}

void render_cell_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state)
{
	unsigned long render_flags = field->get_field_render_flags(data, ui_state->get_cell_data(row, column, _field_address_type_0));

	SET_FLAG(render_flags, _field_render_read_only_bit, ui_state->is_cell_read_only(row, column));

	c_field_information_handler* handler = c_field_information_handler::find_handler(field->field);

	if (handler)
	{
		handler->draw(dc, cell_rect, row, column, data, ui_state, render_flags);
		return;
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
			UINT format = 0;
			CRect render_rect(cell_rect);
			CString str;

			str = (char const*)field->field->definition;
			dc->DrawText(str, -1, render_rect, format);
			break;
		}

		default:
		{
			UINT format = DT_PATH_ELLIPSIS;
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
							dc->DrawText(c_string_resource(53).c_str(), render_rect, DT_RIGHT);
						}

						dc->DrawFrameControl(button_rect, DFC_BUTTON, (data ? 0 : DFCS_INACTIVE) | DFCS_BUTTONPUSH);
						button_rect.DeflateRect(2, 2);

						if (!TEST_FLAG(render_flags, _field_render_default_bit))
						{
							if (data)
							{
								real_argb_color field_render;

								tag_field_get_color(field->field, data, &field_render);
								dc->FillSolidRect(button_rect, RGB(field_render.red * 255.0f + 0.5f, field_render.green * 255.0f + 0.5f, field_render.blue * 255.0f + 0.5f));
							}
						}
						else
						{
							dc->SelectObject(GetStockObject(BLACK_PEN));
							dc->SelectObject(GetStockObject(NULL_BRUSH));
							dc->Rectangle(button_rect);
						}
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

					case _field_string:
					case _field_long_string:
					case _field_string_id:
					case _field_old_string_id:
						if (field->field->definition && field->field->id != 'sted')
						{
							CRect button_rect(render_rect);

							button_rect.left = button_rect.right - button_rect.Height();
							render_rect.right -= button_rect.Height();
							dc->DrawFrameControl(button_rect, DFC_SCROLL, DFCS_SCROLLDOWN);
						}
						break;

					case _field_enum:
					case _field_long_enum:
					case _field_short_block_index:
					case _field_short_block_index_custom_search:
					case _field_long_block_index:
					case _field_long_block_index_custom_search:
						if (!TEST_FLAG(render_flags, _field_render_read_only_bit))
						{
							CRect button_rect(render_rect);

							button_rect.left = button_rect.right - button_rect.Height();
							render_rect.right -= button_rect.Height();
							dc->DrawFrameControl(button_rect, DFC_SCROLL, DFCS_SCROLLDOWN);
						}
						break;

					case _field_tag_reference:
					{
						CRect button_rect(render_rect);

						button_rect.left = button_rect.right - button_rect.Height();
						render_rect.right -= button_rect.Height();

						if (!TEST_FLAG(render_flags, _field_render_read_only_bit))
						{
							dc->DrawFrameControl(button_rect, DFC_BUTTON, DFCS_BUTTONPUSH);
							dc->DrawText(_T("..."), button_rect, DT_CENTER | DT_VCENTER);
						}

						if (!reference_is_valid((tag_reference const*)data))
						{
							dc->SetTextColor(RGB(255, 0, 0));
						}
						break;
					}
				}
			}

			if (!TEST_FLAG(render_flags, _field_render_default_bit) && !TEST_FLAG(render_flags, _field_render_color_name_bit))
			{
				if (data)
				{
					ui_state->format_cell_data(row, column, str, false, NULL, '\n');
				}
				else
				{
					str = c_string_resource(54).c_str();
				}

				dc->DrawText(str, -1, render_rect, format);
			}
			break;
		}
	}
}

static void render_flag_data(CDC* dc, CRect const& cell_rect, long row, long column, field_information* field, void* data, edit_grid_ui_state* ui_state)
{
	CString flags_string;
	CRect render_rect(cell_rect);
	enum_definition const* definition = (enum_definition const*)field->field->definition;
	long button_size = cell_rect.Height() / MAX(definition->count, 1);

	for (long bit = 0; bit < definition->count; ++bit)
	{
		CRect flag_rect(CPoint(render_rect.left, render_rect.top + button_size * bit + 1), CSize(button_size - 1, button_size - 1));
		bool set = false;

		switch (field->field->type)
		{
			case _field_byte_flags:
				set = TEST_FLAG(*(unsigned char*)data, bit);
				break;

			case _field_word_flags:
				set = TEST_FLAG(*(unsigned short*)data, bit);
				break;

			case _field_long_flags:
				set = TEST_FLAG(*(unsigned long*)data, bit);
				break;

			default:
				match_unreachable(THIS_FILE, 385);
				break;
		}

		dc->DrawFrameControl(flag_rect, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (set ? DFCS_CHECKED : 0));

		if (definition->strings[bit])
		{
			wchar_t parsed_string[260];

			field->unpack_name_field(parsed_string, definition->strings[bit], NUMBEROF(parsed_string), NONE);
			flags_string += parsed_string;
		}

		if (bit < definition->count - 1)
		{
			flags_string += _T("\n");
		}
	}

	render_rect.left += button_size + 2;

	UINT format = DT_PATH_ELLIPSIS;

	dc->DrawText(flags_string, -1, render_rect, format);
}

void render_rgb_color(CDC* dc, CRect const& cell_rect, real_rgb_color const* color)
{
	CRect render_rect(cell_rect);
	CRect button_rect(render_rect);

	button_rect.left += button_rect.Width() / 2;
	render_rect.right = button_rect.left;
	dc->DrawText(c_string_resource(53).c_str(), render_rect, DT_RIGHT);
	dc->DrawFrameControl(button_rect, DFC_BUTTON, DFCS_BUTTONPUSH);
	button_rect.DeflateRect(2, 2);
	dc->FillSolidRect(button_rect, RGB(color->red * 255.0f + 0.5f, color->green * 255.0f + 0.5f, color->blue * 255.0f + 0.5f));
}

CString get_cell_tip_text(edit_grid_ui_state* ui_state, long row, long column, field_information* field, CRect const& cell_rect, CPoint point)
{
	CString retval;

	if (field)
	{
		CRect render_rect;

		get_cell_text_rect(cell_rect, render_rect);

		switch (field->field->type)
		{
			case _field_long_flags:
			case _field_word_flags:
			case _field_byte_flags:
			{
				enum_definition const* definition = (enum_definition const*)field->field->definition;
				long button_size = render_rect.Height() / MAX(definition->count, 1);
				long bit;

				for (bit = 0; bit < definition->count; ++bit)
				{
					CRect flag_rect(CPoint(render_rect.left, render_rect.top + button_size * bit + 1), CSize(render_rect.Width(), button_size));

					if (flag_rect.PtInRect(point))
					{
						break;
					}
				}

				if (PIN(bit, 0, definition->count - 1) == bit)
				{
					field_information::unpack_name_field(retval.GetBuffer(64), definition->strings[bit], 64, '#');
					retval.ReleaseBuffer();
				}
				break;
			}

			default:
				field_information::unpack_name_field(retval.GetBuffer(64), field->field->name, 64, '#');
				retval.ReleaseBuffer();
				break;
		}
	}

	return retval;
}
