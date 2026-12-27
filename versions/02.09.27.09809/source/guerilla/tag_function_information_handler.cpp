/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_function_information_handler.h"
#include "editor/function_editor_definitions.h"
#include "guerilla/edit_grid_field_format.h"
#include "guerilla/edit_grid_field_renderer.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/function_grid_field_editor.h"
#include "guerilla/function_tag_information.h"
#include "guerilla/GridCtrl.h"
#include "math/color_math.h"
#include "tag_files/tag_group_template_definitions.h"
#include "tool/tag_block_format_element.h"
#include "toolbox/file_parser.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_function_information_handler.cpp"

enum
{
	k_function_cell_hit_parts = 0x7f              /* the last part is only a text */
};

#define FIELD_DELIMITER '#'
#define VALUE_DELIMITER ','

/* ---------- globals */

extern tag_struct_definition mapping_function;

/* ---------- classes */

/* a field that the editor of a function shows; its address does not depend on the element of a block */
class c_function_field_information : public field_information
{
public:
	c_function_field_information(s_function_miscellaneous_value_definition const& value_definition, tag_information* tag_info) :
		field_information(NULL, value_definition.field, NONE, tag_field_size(value_definition.field), const_cast<void*>(value_definition.address), tag_info)
	{
	}

	virtual void reset_address(void* element_address)
	{
	}
};

/* goes through all the fields of an element and of the blocks in it */
template<typename t_address>
class c_tag_flexporter
{
public:
	virtual void handle_field(tag_block const* block, tag_field const* field, t_address address, t_address element) = 0;

	void walk(tag_block const* block, tag_field const* fields, t_address address, t_address element)
	{
		c_tag_field_scanner field_scanner(fields, address);

		field_scanner.add_all_scan_types();
		while (field_scanner.next())
		{
			handle_field(block, field_scanner.field(), const_cast<t_address>(field_scanner.address()), element);
			if (field_scanner.type() == _field_block)
			{
				tag_block const* child_block = static_cast<tag_block const*>(field_scanner.address());

				for (long element_index = 0; element_index < child_block->count; element_index++)
				{
					t_address child_element = tag_block_get_element(child_block, element_index);

					walk(child_block, child_block->definition->current_field_set->field_ptr, child_element, child_element);
				}
			}
		}
	}
};

/* writes the fields, each with FIELD_DELIMITER behind it */
class c_tag_exporter : public c_tag_flexporter<void const*>
{
public:
	c_tag_exporter(long tag_index) :
		m_tag_index(tag_index)
	{
	}

	virtual void handle_field(tag_block const* block, tag_field const* field, void const* address, void const* element)
	{
		char field_text[256];

		format_field_with_handler(m_tag_index, field, address, element, block, field_text, sizeof(field_text), true, VALUE_DELIMITER);
		m_text += field_text;
		m_text += FIELD_DELIMITER;
	}

	CString get_text() const
	{
		return m_text;
	}

private:
	long m_tag_index;
	CString m_text;
};

/* reads what c_tag_exporter has written */
class c_tag_importer : public c_tag_flexporter<void*>
{
public:
	c_tag_importer(char* text, unsigned long size) :
		m_parser(text, size, "#")
	{
	}

	virtual void handle_field(tag_block const* block, tag_field const* field, void* address, void* element)
	{
		m_parser.advance_line();
		parse_field(field, &m_parser, address);
	}

	file_parser* get_parser()
	{
		return &m_parser;
	}

private:
	safe_file_parser m_parser;
};

/* the part of the cell under a point, or NONE */
static long get_part_under_point(long tag_index, c_function_editor_definition* function_editor, c_function_definition* function, CRect const& cell_rect, CPoint point, unsigned long render_flags, unsigned long parts)
{
	CRect edit_bounds[k_function_cell_part_count];
	long part_index;

	get_function_cell_layout(tag_index, function_editor, function, cell_rect, render_flags, edit_bounds);
	for (part_index = 0; part_index < k_function_cell_part_count; part_index++)
	{
		if (TEST_FLAG(parts, part_index) && PtInRect(&edit_bounds[part_index], point))
		{
			break;
		}
	}

	return part_index == k_function_cell_part_count ? NONE : part_index;
}

/* the name of what was chosen for a parameter */
CString get_function_value_name(long tag_index, s_function_value_definition const* value_definition, char const* value_string, long value_index)
{
	CString retval;

	switch (value_definition->type)
	{
	case _function_value_block_index:
		format_block_element_name(tag_index, static_cast<tag_block const*>(value_definition->definition), value_index, retval.GetBuffer(256), 256);
		retval.ReleaseBuffer();
		break;
	case _function_value_enum:
	{
		enum_definition const* definition = static_cast<enum_definition const*>(value_definition->definition);

		retval = PIN(value_index, 0, definition->count - 1) == value_index ? definition->strings[value_index] : "BAD";
		break;
	}
	case _function_value_string - 1:
	case _function_value_string:
		retval = value_string;
		break;
	}

	return retval;
}

struct s_function_cell_layout
{
	CRect edit_bounds[k_function_cell_part_count];
};

/* the functions, custom fields with the id 'fned' */
class c_function_information_handler : public c_field_information_handler
{
public:
	/* the text is what format() writes, or FUNCTION_GRID_COMMAND_ID, a command of the grid and its values */
	virtual void parse(tag_field const* field, file_parser* parser, void* address)
	{
		c_function_editor_definition* function_editor = static_cast<c_function_editor_definition*>(const_cast<void*>(field->definition));
		c_function_definition* function = static_cast<c_function_definition*>(address);
		unsigned long function_edit_class;

		parser->get_tag(&function_edit_class, VALUE_DELIMITER);
		switch (function_edit_class)
		{
		case 'fncp':
		{
			CString function_string;

			parser->get_string(function_string.GetBuffer(1024), 1024, '\0');
			function_string.ReleaseBuffer();

			c_tag_importer function_importer(function_string.GetBuffer(1024), 1024);
			tag_field const* fields = mapping_function.struct_block_definition->current_field_set->field_ptr;

			function_importer.walk(NULL, fields, function, NULL);
			function->verify_data();

			file_parser* field_parser = function_importer.get_parser();

			while (field_parser->try_to_advance_line())
			{
				char field_name[128];

				field_parser->get_string(field_name, sizeof(field_name), VALUE_DELIMITER);

				for (long parameter_index = 0, parameter_count = function_editor->get_miscellaneous_parameter_count(function); parameter_index < parameter_count; parameter_index++)
				{
					s_function_miscellaneous_value_definition misc_value;

					if (function_editor->get_miscellaneous_parameter_definition(function, parameter_index, &misc_value))
					{
						char misc_field_name[128];

						field_information::unpack_name_field(misc_field_name, misc_value.field->name, sizeof(misc_field_name), NONE);
						if (strncmp(misc_field_name, field_name, strlen(field_name)) == 0)
						{
							try
							{
								parse_field(misc_value.field, field_parser, const_cast<void*>(misc_value.address));
							}
							catch (...)
							{
							}
						}
					}
				}
			}
			break;
		}

		case FUNCTION_GRID_COMMAND_ID:
		{
			long edit_type;
			long index;

			parser->get_long_integer(&edit_type, VALUE_DELIMITER);
			switch (edit_type)
			{
			case _function_cell_part_graph:
				if (function->get_function_type() == c_function_definition::_function_type_constant && !function->get_color_graph_type())
				{
					long graph_count;
					real constant;

					parser->get_long_integer(&graph_count, VALUE_DELIMITER);
					function->set_ranged(graph_count == 2);
					parser->get_real(&constant, VALUE_DELIMITER);
					function->set_constant(0, constant);
					if (graph_count == 2)
					{
						parser->get_real(&constant, VALUE_DELIMITER);
						function->set_constant(1, constant);
					}
				}
				break;
			case _function_cell_part_first_color:
			case _function_cell_part_first_color + 1:
			case _function_cell_part_first_color + 2:
			case _function_cell_part_last_color:
				if (function->get_function_type() == c_function_definition::_function_type_constant && function->get_color_graph_type())
				{
					long color;

					parser->get_long_integer(&color, '\t');
					function->set_color(edit_type - _function_cell_part_first_color, color);
				}
				break;
			case _function_cell_part_range_input:
				if (function_editor)
				{
					char range_string[256];

					parser->get_string(range_string, sizeof(range_string), VALUE_DELIMITER);
					parser->get_long_integer(&index, VALUE_DELIMITER);
					function_editor->initialize();
					function_editor->set_function_parameter_value_index(function, _function_parameter_range, range_string, index);
				}
				break;
			default:
				match_unreachable(THIS_FILE, 341);
				break;
			}
			break;
		}
		}
	}

	virtual char* format(long tag_index, tag_field const* field, void const* data, void const* parent_element, tag_block const* parent_block, char* buffer, long buffer_size, bool verbose, char separator)
	{
		if (data)
		{
			c_function_editor_definition* function_editor = static_cast<c_function_editor_definition*>(const_cast<void*>(field->definition));
			c_function_definition* function = static_cast<c_function_definition*>(const_cast<void*>(data));
			c_tag_exporter function_exporter(tag_index);

			tag_field const* fields = mapping_function.struct_block_definition->current_field_set->field_ptr;

			function_exporter.walk(parent_block, fields, data, parent_element);

			CString exported_text = function_exporter.get_text();
			char tag_buffer[5];

			csnzprintf(buffer, buffer_size, "%s,%s", tag_to_string('fncp', tag_buffer), static_cast<char const*>(exported_text));

			for (long parameter_index = 0, parameter_count = function_editor->get_miscellaneous_parameter_count(function); parameter_index < parameter_count; parameter_index++)
			{
				s_function_miscellaneous_value_definition misc_value;

				if (function_editor->get_miscellaneous_parameter_definition(function, parameter_index, &misc_value))
				{
					char misc_field_name[128];
					char field_text[256];

					field_information::unpack_name_field(misc_field_name, misc_value.field->name, sizeof(misc_field_name), NONE);
					format_field_with_handler(tag_index, misc_value.field, misc_value.address, parent_element, parent_block, field_text, sizeof(field_text), true, VALUE_DELIMITER);
					csnzappendf(buffer, buffer_size, "#%s,%s", misc_field_name, field_text);
				}
			}
		}
		else
		{
			csstrnzcpy(buffer, "", buffer_size);
		}

		return buffer;
	}

	virtual long get_height(CGridCtrl* grid, CGridCellBase* cell, void const* data, unsigned long render_flags)
	{
		c_function_definition const* function = static_cast<c_function_definition const*>(data);

		if (function)
		{
			temporary[0] = '\0';

			for (long i = 0, count = function->get_color_count() == 0 ? function->get_graph_count() : function->get_color_count(); i < count; i++)
			{
				csstrnzcat(temporary, i == 0 ? "0" : "0\n", sizeof(temporary));
			}

			return cell->GetTextExtent(0, 0, temporary).cy;
		}

		return cell->GetTextExtent(0, 0, "0").cy;
	}

		virtual long hit_test(edit_grid_ui_state* ui_state, long row, long column, void* data, CRect const& cell_rect, CPoint point, long button, unsigned long render_flags)
	{
		long tag_index = ui_state->get_tag_index_from_column(column);
		c_function_editor_definition* function_editor = static_cast<c_function_editor_definition*>(const_cast<void*>(ui_state->get_field_info(row)->field->definition));

		return get_part_under_point(tag_index, function_editor, static_cast<c_function_definition*>(data), cell_rect, point, render_flags, k_function_cell_hit_parts);
	}

	virtual void draw(CDC* dc, CRect const& cell_rect, long row, long column, void* data, edit_grid_ui_state* ui_state, unsigned long render_flags)
	{
		CRect render_rect(cell_rect);
		tag_field const* field = ui_state->get_field_info(row)->field;
		long tag_index = ui_state->get_tag_index_from_column(column);
		c_function_definition* function = static_cast<c_function_definition*>(data);
		bool enabled = !TEST_FLAG(render_flags, _field_render_read_only_bit) || !ui_state->is_cell_read_only(row, column);

		if (enabled || function)
		{
			CRect button_rect(render_rect);

			button_rect.left = button_rect.right - button_rect.Height();
			render_rect.right -= button_rect.Height();
			dc->DrawFrameControl(button_rect, DFC_BUTTON, DFCS_BUTTONPUSH);
			dc->DrawText("f()", button_rect, DT_CENTER | DT_VCENTER);
		}

		if (function)
		{
			c_function_editor_definition* function_editor = static_cast<c_function_editor_definition*>(const_cast<void*>(field->definition));

			if (function_editor)
			{
				function_editor->initialize();
			}

			s_function_cell_layout layout;

			get_function_cell_layout(tag_index, function_editor, function, cell_rect, render_flags, layout.edit_bounds);

			switch (function->get_function_type())
			{
			case c_function_definition::_function_type_constant:
				if (!function->get_color_count())
				{
					CString str;

					switch (function->get_graph_count())
					{
					case 1:
						str.Format("value: %.2f", function->get_clamp_range_min());
						break;
					case 2:
						str.Format("start: %.2f\nend:   %.2f", function->get_clamp_range_min(), function->get_clamp_range_max());
						break;
					}
					dc->DrawText(str, -1, layout.edit_bounds[_function_cell_part_graph], 0);
				}
				else
				{
					CString str;
					long color_count = function->get_color_count();

					switch (color_count)
					{
					case 1:
						str = "color: ";
						break;
					case 2:
						str = "start:\nend:";
						break;
					case 3:
						str = "start:\n\nend:";
						break;
					case 4:
						str = "start:\n\n\nend:";
						break;
					}
					dc->DrawText(str, -1, layout.edit_bounds[_function_cell_part_graph], 0);

					for (long color_index = 0; color_index < color_count; color_index++)
					{
						pixel32 pixel = function->get_color(color_index);
						real_rgb_color real_color;

						pixel32_to_real_rgb_color(pixel, &real_color);
						render_rgb_color(dc, layout.edit_bounds[_function_cell_part_first_color + color_index], &real_color);
					}
				}
				break;
			default:
				dc->DrawText("<function data goes here>", -1, render_rect, 0);
				break;
			}

			if (function_editor && function_editor->function_parameter_valid(tag_index, function, _function_parameter_range) && (enabled || function->get_graph_count() == 2))
			{
				long text_height;

				{
					CSize text_size = dc->GetTextExtent("0");
					CRect range_rect(layout.edit_bounds[_function_cell_part_ranged_button]);

					text_height = text_size.cy;
					range_rect.bottom = range_rect.top + MIN(cell_rect.Height(), text_height);
					range_rect.right = range_rect.left + MIN(range_rect.Height(), range_rect.Width());
					dc->DrawFrameControl(range_rect, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (function->get_ranged() ? DFCS_CHECKED : 0));
				}

				CString str("range: ");

				{
					s_function_value_definition range_definition;
					char range_string[256];
					long range_index;

					if (function_editor->get_parameter_definition(tag_index, function, _function_parameter_range, &range_definition) &&
						function_editor->get_function_parameter_value_index(tag_index, function, _function_parameter_range, range_string, sizeof(range_string), &range_index))
					{
						str += get_function_value_name(tag_index, &range_definition, range_string, range_index);
					}
				}
				dc->DrawText(str, -1, layout.edit_bounds[_function_cell_part_range_input], 0);

				if (enabled)
				{
					s_function_value_definition value_def;

					if (function_editor->get_parameter_definition(tag_index, function, _function_parameter_range, &value_def) && value_def.definition)
					{
						CRect enum_rect(layout.edit_bounds[_function_cell_part_range_input]);

						enum_rect.bottom = enum_rect.top + MIN(cell_rect.Height(), text_height);
						enum_rect.left = enum_rect.right - MIN(enum_rect.Height(), enum_rect.Width());
						dc->DrawFrameControl(enum_rect, DFC_SCROLL, DFCS_SCROLLDOWN);
					}
				}
			}
		}
	}

	virtual bool get_background_color(tag_field const* field, COLORREF* bk_color, long row, long column, void* data, edit_grid_ui_state* ui_state)
	{
		c_function_definition* function = static_cast<c_function_definition*>(data);

		match_assert(THIS_FILE, 451, bk_color);

		// other functions than constants cannot be edited in the grid
		if (column >= 0 && (!function || function->get_function_type() == c_function_definition::_function_type_constant))
		{
			*bk_color = GetSysColor(COLOR_WINDOW);
		}
		else
		{
			*bk_color = RGB(
				PIN(global_real_rgb_salmon->red * 255.0f, 0.0f, 255.0f),
				PIN(global_real_rgb_salmon->green * 255.0f, 0.0f, 255.0f),
				PIN(global_real_rgb_salmon->blue * 255.0f, 0.0f, 255.0f));
		}

		return true;
	}

	virtual bool handles_field(tag_field const* field)
	{
		return field->id == 'fned';
	}

	virtual unsigned long get_field_id()
	{
		return 'fned';
	}
};

/* ---------- globals */

static c_function_information_handler g_function_information_handler;

/* ---------- code */

c_function_tag_information::c_function_tag_information(c_function_editor_definition* function_editor, c_function_definition* function) :
	m_function_editor(function_editor),
	m_function(function)
{
	s_tag_template_parameter function_parameter;

	tag_template_build_function_parameter("", function_editor, &function_parameter);
	m_function_field.name = "function";
	m_function_field.id = function_parameter.id;
	m_function_field.type = function_parameter.type;
	m_function_field.definition = function_parameter.definition;
}

bool c_function_tag_information::create_tag_fields_recursive(block_information* parent_field, field_information** first_created_field, tag_field* fields, void* address)
{
	m_function_editor->initialize();

	s_function_miscellaneous_value_definition fake_function_parameter;

	fake_function_parameter.field = &m_function_field;
	fake_function_parameter.address = m_function;
	*first_created_field = new c_function_field_information(fake_function_parameter, this);
	first_created_field = &(*first_created_field)->next_field;

	long parameter_count = m_function_editor->get_miscellaneous_parameter_count(m_function);

	for (long parameter_index = 0; parameter_index < parameter_count; parameter_index++)
	{
		s_function_miscellaneous_value_definition misc_value;

		if (m_function_editor->get_miscellaneous_parameter_definition(m_function, parameter_index, &misc_value))
		{
			*first_created_field = new c_function_field_information(misc_value, this);
			first_created_field = &(*first_created_field)->next_field;
		}
	}

	return true;
}
