/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/GridCtrl.h"
#include "cseries/cseries.h"
#include "guerilla/edit_grid_edit_state.h"
#include <deque>
#include <string>
#include <boost/tokenizer.hpp>
#include "guerilla/edit_grid_field_editor.h"
#include "guerilla/edit_grid_ui_state.h"
#include "guerilla/edit_grid_visual_state.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "toolbox/file_parser.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\edit_grid_edit_state.cpp";

#define SOURCE_FILE ".\\edit_grid_edit_state.cpp"

/* ---------- structures */

class text_grid
{
public:
	text_grid(CString text, const wchar_t* column_delimiters, const wchar_t* row_delimiters);

	long get_row_count() const
	{
		return m_rows.size();
	}

	long get_column_count(long row) const
	{
		return m_rows[row].size();
	}

	CString text_at(long row, long column) const;

private:
	std::deque<std::deque<CString> > m_rows;
};

class edit_grid_edit_state::impl
{
public:
	impl(CGridCtrl* grid, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state) :
		m_grid(grid),
		m_ui_state(ui_state),
		m_visual_state(visual_state),
		m_field_editor(NULL)
	{
	}

	void begin_editing(long row, long column, const CRect& rectangle, unsigned int first_character, bool custom);

	void end_editing()
	{
		if (m_field_editor)
		{
			m_field_editor->end_editing(true);
			m_field_editor = NULL;
		}
	}

	void apply_editing(long row, long column, CString text, long selection);
	void reset_cell(long row, long column);
	bool can_edit_cell(long row, long column, unsigned int first_character, bool custom) const;

	CString copy_text_from_selection();
	void paste_text_to_selection(CString text);
	void paste_text_to_cell(long row, long column, CString text);

private:
	void paste_text_internal(long first_row, long first_column, long row_count, long column_count, const text_grid& text);

	CGridCtrl* m_grid;
	edit_grid_ui_state* m_ui_state;
	edit_grid_visual_state* m_visual_state;
	edit_grid_field_editor* m_field_editor;
};

/* ---------- code */

edit_grid_edit_state::edit_grid_edit_state(CGridCtrl* grid, edit_grid_ui_state* ui_state, edit_grid_visual_state* visual_state) :
	m_impl(match_debug_new(368) impl(grid, ui_state, visual_state))
{
}

edit_grid_edit_state::~edit_grid_edit_state()
{
}

void edit_grid_edit_state::begin_editing(long row, long column, const CRect& rectangle, unsigned int first_character, bool custom)
{
	m_impl->begin_editing(row, column, rectangle, first_character, custom);
}

void edit_grid_edit_state::impl::begin_editing(long row, long column, const CRect& rectangle, unsigned int first_character, bool custom)
{
	void* address = m_ui_state->get_cell_data(row, column, _field_address_type_2);

	field_information* cell_field = m_ui_state->get_field_info(row);

	if (cell_field->field->type == _field_block || can_edit_cell(row, column, first_character, custom) && address)
	{
		field_information* field = m_ui_state->get_field_info(row);

		m_field_editor = get_grid_field_editor(field->field, custom);

		if (m_field_editor)
		{
			field->address = address;

			long physical_row = m_visual_state->logical_row_to_physical_row(row);
			long physical_column = m_visual_state->logical_column_to_physical_column(column);

			m_field_editor->start_editing(m_grid, rectangle, physical_row, physical_column, field, m_ui_state, m_visual_state, first_character);
		}
	}
}

bool edit_grid_edit_state::impl::can_edit_cell(long row, long column, unsigned int first_character, bool custom) const
{
	field_information* field = m_ui_state->get_field_info(row);
	edit_grid_field_editor* field_editor = get_grid_field_editor(field->field, custom);

	return field_editor && field_editor->can_edit_cell(m_ui_state->is_cell_read_only(row, column), first_character);
}

void edit_grid_edit_state::apply_editing(long row, long column, CString text, long selection)
{
	m_impl->apply_editing(row, column, text, selection);
}

void edit_grid_edit_state::impl::apply_editing(long row, long column, CString new_text, long selection)
{
	void* address = m_ui_state->get_cell_data(row, column, _field_address_type_4);

	if (!m_ui_state->is_cell_read_only(row, column) && address)
	{
		field_information* field = m_ui_state->get_field_info(row);

		switch (field->field->type)
		{
		case _field_block:
			break;
		default:
			{
				CStringA text(new_text);
				long buffer_size = text.GetLength() + 1;
				safe_file_parser parser(text.GetBuffer(buffer_size), buffer_size, "\r\n");

				parser.advance_line();

				try
				{
					field->parse(&parser, address);
					m_ui_state->set_cell_modified(row, column, true);
				}
				catch (std::exception const&)
				{
				}

				text.ReleaseBuffer();
			}
			break;
		}
	}
}

void edit_grid_edit_state::end_editing()
{
	m_impl->end_editing();
}

void edit_grid_edit_state::reset_cell(long row, long column)
{
	m_impl->reset_cell(row, column);
}

void edit_grid_edit_state::impl::reset_cell(long row, long column)
{
	void* address = m_ui_state->get_cell_data(row, column, _field_address_type_5);

	if (!m_ui_state->is_cell_read_only(row, column) && m_visual_state->is_cell_selected(row, column) && address)
	{
		m_ui_state->get_field_info(row)->reset_field(address);
		tags_interface::tag_set_modified(m_ui_state->get_tag_index_from_column(column), true);
	}
}

CString edit_grid_edit_state::copy_text_from_selection() const
{
	return m_impl->copy_text_from_selection();
}

CString edit_grid_edit_state::impl::copy_text_from_selection()
{
	CString copied_text;

	if (m_visual_state->get_selected_count())
	{
		long row;
		long last_row = m_visual_state->get_max_selected_row();
		bool first_row = true;

		for (row = m_visual_state->get_min_selected_row(); row <= last_row; row++)
		{
			if (m_visual_state->is_row_enabled(row))
			{
				if (!first_row)
				{
					copied_text += '\n';
				}

				long column;
				long last_column = m_visual_state->get_max_selected_col();

				for (column = m_visual_state->get_min_selected_col(); column <= last_column; column++)
				{
					field_information* field = m_ui_state->get_field_info(row);

					if (m_visual_state->is_cell_selected(row, column))
					{
						CString field_text;

						m_ui_state->format_cell_data(row, column, field_text, true, NULL, ',');
						copied_text += field_text;
					}

					if (column != last_column)
					{
						copied_text += '\t';
					}
				}

				first_row = false;
			}
		}
	}

	return copied_text;
}

void edit_grid_edit_state::paste_text_to_selection(CString text)
{
	m_impl->paste_text_to_selection(text);
}

void edit_grid_edit_state::impl::paste_text_to_selection(CString text)
{
	edit_grid_cell focus_cell;

	focus_cell.row = m_visual_state->get_min_selected_row();
	focus_cell.column = m_visual_state->get_min_selected_col();

	if (focus_cell.row >= 0 && focus_cell.column >= 0)
	{
		long row_count = m_visual_state->get_max_selected_row() - m_visual_state->get_min_selected_row() + 1;
		long column_count = m_visual_state->get_max_selected_col() - m_visual_state->get_min_selected_col() + 1;

		paste_text_internal(focus_cell.row, focus_cell.column, row_count, column_count, text_grid(text, L"\t", L"\n"));
	}
}

text_grid::text_grid(CString grid_text, const wchar_t* column_delimiters, const wchar_t* row_delimiters)
{
	typedef boost::char_separator<wchar_t> separator;
	typedef boost::tokenizer<separator, std::wstring::const_iterator, std::wstring> tokenizer;

	std::wstring data(grid_text);
	separator row_delim(row_delimiters);
	tokenizer row_tok(data, row_delim);

	for (tokenizer::iterator row_iter = row_tok.begin(), row_end = row_tok.end(); row_iter != row_end; ++row_iter)
	{
		separator col_delim(column_delimiters);
		tokenizer col_tok(*row_iter, col_delim);
		tokenizer::iterator col_iter = col_tok.begin();
		tokenizer::iterator col_end = col_tok.end();

		m_rows.push_back(std::deque<CString>());

		std::deque<CString>& cells = m_rows.back();

		for (; col_iter != col_end; ++col_iter)
		{
			cells.push_back(col_iter->c_str());
		}
	}
}

void edit_grid_edit_state::impl::paste_text_internal(long first_row, long first_column, long row_count, long column_count, const text_grid& text)
{
	tags_interface::suspend_notifications();

	long text_row_count = text.get_row_count();
	long i;
	long paste_row_count = text_row_count == 1 && row_count > 0 ? row_count : text_row_count;

	for (i = 0; i < paste_row_count; i++)
	{
		long row = first_row + i;

		if (row >= 0)
		{
			long grid_row_count = m_visual_state->get_row_count();

			while (row < grid_row_count && !m_visual_state->is_row_enabled(row))
			{
				row++;
				first_row++;
			}

			if (row < grid_row_count)
			{
				long text_row = i % text_row_count;
				long text_column_count = text.get_column_count(text_row);
				long j;
				long paste_column_count = text_column_count == 1 && column_count > 0 ? column_count : text_column_count;

				for (j = 0; j < paste_column_count; j++)
				{
					long column = first_column + j;
					long text_column = j % text_column_count;

					if (column >= 0 && m_visual_state->does_cell_exist(row, column) && m_visual_state->is_cell_selected(row, column))
					{
						CString pasted_text = text.text_at(text_row, text_column);

						if (!pasted_text.IsEmpty())
						{
							void* address = m_ui_state->get_cell_data(row, column, _field_address_type_3);
							field_information* field = m_ui_state->get_field_info(row);

							if (address && !m_ui_state->is_cell_read_only(row, column))
							{
								long buffer_size = pasted_text.GetLength() + 1;
								char* t_pasted_text = match_debug_new(333) char[buffer_size];

								match_assert(SOURCE_FILE, 334, t_pasted_text);
								csstrnzcpy(t_pasted_text, c_string_converter(pasted_text).get_utf8(), buffer_size);

								safe_file_parser parser(t_pasted_text, buffer_size, "\r\n");

								parser.advance_line();

								try
								{
									field->parse(&parser, address);
									m_ui_state->set_cell_modified(row, column, true);
								}
								catch (std::exception const&)
								{
								}

								delete[] t_pasted_text;
							}
						}
					}
				}
			}
		}
	}

	m_grid->Invalidate();
	tags_interface::resume_notifications();
}

/* nobody calls it, and the name is made up */
void edit_grid_edit_state::paste_text_to_cell(long row, long column, CString text)
{
	m_impl->paste_text_to_cell(row, column, text);
}

void edit_grid_edit_state::impl::paste_text_to_cell(long row, long column, CString text)
{
	paste_text_internal(row, column, NONE, NONE, text_grid(text, L"\t", L"\n"));
}

CString text_grid::text_at(long row, long column) const
{
	CString retval;

	if (row < get_row_count() && column < get_column_count(row))
	{
		retval = m_rows[row][column];
	}

	return retval;
}

bool edit_grid_edit_state::can_edit_cell(long row, long column, unsigned int first_character, bool custom) const
{
	return m_impl->can_edit_cell(row, column, first_character, custom);
}
