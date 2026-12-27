/* ---------- headers */

#include "stdafx.h"
#include "guerilla/ai_dialogue_view.h"
#include "guerilla/ai_dialogue_document.h"

#include "cseries/cseries.h"
#include "guerilla/GridCell.h"
#include "guerilla/InPlaceEdit.h"
#include "guerilla/InPlaceList.h"
#include "guerilla/number_text_validators.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/tags_interface.h"
#include "toolbox/misc_helpers.h"

#include <algorithm>

/* ---------- constants */

enum
{
	IDC_DIALOGUE_GRID = 0x4242
};

enum
{
	_dialogue_column_category = 0,
	_dialogue_column_tag_name,
	_dialogue_column_permutation,
	_dialogue_column_play_fraction,
	_dialogue_column_manual_skip_fraction,
	k_dialogue_column_count
};

/* ---------- globals */

static CRealFractionTextValidator skip_fraction_validator;

CRuntimeClass* g_ai_dialogue_view_class = RUNTIME_CLASS(c_ai_dialogue_view);

/* ---------- types */

/* a cell that shows something of a permutation of a sound */
class c_sound_permutation_field_cell : public CGridCell
{
public:
	c_sound_permutation_field_cell(CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		m_is_new(is_new),
		m_tag_index(tag_index),
		m_pitch_range_index(pitch_range_index),
		m_permutation_index(permutation_index)
	{
		m_pGrid = grid;
	}

	virtual COLORREF GetTextClr() const
	{
		return m_is_new ? RGB(255, 0, 0) : m_crBkClr;
	}

	long get_tag_index() const
	{
		return m_tag_index;
	}

	sound_definition* get_sound() const
	{
		return (sound_definition*)tag_get(SOUND_DEFINITION_TAG, m_tag_index);
	}

	int compare(c_sound_permutation_field_cell const* other) const;

	s_sound_permutation* get_permutation() const;
	s_sound_permutation_raw_info* get_raw_info() const;

protected:
	s_sound_pitch_range* get_pitch_range() const
	{
		s_sound_pitch_range* pitch_range = NULL;
		sound_definition* sound = (sound_definition*)tag_get(SOUND_DEFINITION_TAG, m_tag_index);

		if (PIN(m_pitch_range_index, 0, sound->pitch_ranges.count - 1) == m_pitch_range_index)
		{
			pitch_range = sound_definition_get_pitch_range(sound, m_pitch_range_index);
		}

		return pitch_range;
	}

	bool m_is_new;
	long m_tag_index;
	long m_pitch_range_index;
	long m_permutation_index;
};

/* a cell that plays the permutation instead of being edited */
class c_sound_read_only_play_cell : public c_sound_permutation_field_cell
{
public:
	c_sound_read_only_play_cell(c_ai_dialogue_view* view, CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		c_sound_permutation_field_cell(grid, is_new, tag_index, pitch_range_index, permutation_index),
		m_view(view)
	{
	}

	virtual BOOL Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character);

protected:
	c_ai_dialogue_view* m_view;
};

class c_sound_category_name_cell : public c_sound_read_only_play_cell
{
public:
	c_sound_category_name_cell(c_ai_dialogue_view* view, CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		c_sound_read_only_play_cell(view, grid, is_new, tag_index, pitch_range_index, permutation_index)
	{
	}

	virtual CString GetText() const
	{
		char const* name = tag_get_name(get_tag_index());
		CString text = path_add_parent_directory(name, tag_name_strip_path(name));
		int length = text.Find('\\');
	
		if (length != -1)
		{
			text = text.Left(length);
		}
	
		if (tags_interface::tag_get_modified(get_tag_index()))
		{
			text = "*" + text;
		}
	
		return text;
	}
};

class c_sound_tag_name_cell : public c_sound_read_only_play_cell
{
public:
	c_sound_tag_name_cell(c_ai_dialogue_view* view, CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		c_sound_read_only_play_cell(view, grid, is_new, tag_index, pitch_range_index, permutation_index)
	{
	}

	virtual CString GetText() const;
};

class c_sound_permutation_name_cell : public c_sound_read_only_play_cell
{
public:
	c_sound_permutation_name_cell(c_ai_dialogue_view* view, CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index);
};

class c_sound_permutation_skip_fraction_cell : public c_sound_permutation_field_cell
{
public:
	c_sound_permutation_skip_fraction_cell(CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		c_sound_permutation_field_cell(grid, is_new, tag_index, pitch_range_index, permutation_index)
	{
	}

	virtual CString GetText() const;
	virtual BOOL HitTest(int row, int column, POINT point, LPRECT rectangle);
	virtual BOOL Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character);
	virtual BOOL ValidateEdit(CString text);
};

class c_sound_permutation_manual_skip_fraction_cell : public c_sound_permutation_field_cell
{
public:
	c_sound_permutation_manual_skip_fraction_cell(CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
		c_sound_permutation_field_cell(grid, is_new, tag_index, pitch_range_index, permutation_index)
	{
	}

	virtual CString GetText() const
	{
		CString text;
		if (uses_manual_skip_fraction())
		{
			text.Format("%.2f", get_permutation()->skip_fraction);
		}
	
		return text;
	}
	virtual BOOL HitTest(int row, int column, POINT point, LPRECT rectangle);
	virtual BOOL Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character)
	{
		if (!tags_interface::tag_is_read_only(m_tag_index))
		{
			if (uses_manual_skip_fraction())
			{
				s_sound_permutation* permutation = get_permutation();
	
				if (permutation)
				{
					CString text;
	
					text.Format("%.2f", permutation->skip_fraction);
					new CInPlaceEdit(GetGrid(), rectangle, 0, id, row, column, text, character, &skip_fraction_validator);
				}
			}
		}
	
		return FALSE;
	}
	virtual BOOL ValidateEdit(CString text)
	{
		if (uses_manual_skip_fraction())
		{
			s_sound_permutation* permutation = get_permutation();
	
			if (permutation)
			{
				permutation->skip_fraction = (real)atof(text);
			}
		}
	
		return TRUE;
	}

private:
	/* the fraction only counts when the permutation has no named one */
	bool uses_manual_skip_fraction() const
	{
		s_sound_permutation_raw_info* raw_info = get_raw_info();

		return raw_info && raw_info->skip_fraction_name == _string_id_empty_string;
	}
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(c_ai_dialogue_view, CView)

BEGIN_MESSAGE_MAP(c_ai_dialogue_view, CView)
	ON_COMMAND(ID_EDIT_PASTE, OnEditPaste)
	ON_COMMAND(ID_EDIT_COPY, OnEditCopy)
	ON_COMMAND_EX(ID_FILE_SAVE, OnFileSave)
	ON_WM_SIZING()
	ON_WM_SIZE()
	ON_WM_SETFOCUS()
	ON_WM_DESTROY()
	ON_NOTIFY(GVN_ENDLABELEDIT, IDC_DIALOGUE_GRID, OnEndLabelEdit)
END_MESSAGE_MAP()

/* ---------- code */

int c_sound_permutation_field_cell::compare(c_sound_permutation_field_cell const* other) const
{
	if (other->m_tag_index == m_tag_index)
	{
		long other_index = other->m_pitch_range_index;
		long index = m_pitch_range_index;

		if (other_index == index)
		{
			index = m_permutation_index;
			other_index = other->m_permutation_index;
		}

		return index - other_index;
	}

	return csstricmp(tag_get_name(m_tag_index), tag_get_name(other->m_tag_index));
}

s_sound_permutation* c_sound_permutation_field_cell::get_permutation() const
{
	s_sound_permutation* permutation = NULL;
	s_sound_pitch_range* pitch_range = get_pitch_range();

	if (pitch_range && PIN(m_permutation_index, 0, pitch_range->permutations.count - 1) == m_permutation_index)
	{
		permutation = sound_pitch_range_get_permutation(pitch_range, m_permutation_index);
	}

	return permutation;
}

BOOL c_sound_permutation_manual_skip_fraction_cell::HitTest(int row, int column, POINT point, LPRECT rectangle)
{
	return CRect(rectangle).PtInRect(point);
}

s_sound_permutation_raw_info* c_sound_permutation_field_cell::get_raw_info() const
{
	s_sound_permutation_raw_info* raw_info = NULL;
	s_sound_permutation* permutation = get_permutation();

	if (permutation)
	{
		raw_info = sound_definition_get_current_permutation_raw_info(get_tag_index(), permutation->permutation_info_index);
	}

	return raw_info;
}

BOOL c_sound_read_only_play_cell::Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character)
{
	if (character == VK_SPACE || character == VK_RETURN || character == VK_LBUTTON)
	{
		m_view->play(this);
	}

	return FALSE;
}

CString c_sound_tag_name_cell::GetText() const
{
	return tag_name_strip_path(tag_get_name(get_tag_index()));
}

c_sound_permutation_name_cell::c_sound_permutation_name_cell(c_ai_dialogue_view* view, CGridCtrl* grid, bool is_new, long tag_index, long pitch_range_index, long permutation_index) :
	c_sound_read_only_play_cell(view, grid, is_new, tag_index, pitch_range_index, permutation_index)
{
	CString text;
	sound_definition* sound = (sound_definition*)tag_get(SOUND_DEFINITION_TAG, m_tag_index);
	s_sound_pitch_range* pitch_range = get_pitch_range();
	s_sound_permutation* permutation = get_permutation();

	if (permutation)
	{
		if (sound->pitch_ranges.count > 1)
		{
			text.AppendFormat("%s:%s", string_id_get_string_const(sound_pitch_range_get_name(pitch_range)), string_id_get_string_const(sound_permutation_get_name(permutation)));
		}
		else
		{
			text.AppendFormat("%s", string_id_get_string_const(sound_permutation_get_name(permutation)));
		}
	}
	else
	{
		text += "<this broke>";
	}

	SetText(text);
}

CString c_sound_permutation_skip_fraction_cell::GetText() const
{
	CString text;
	s_sound_permutation_raw_info* raw_info = get_raw_info();

	if (raw_info)
	{
		text = string_id_get_string_const(raw_info->skip_fraction_name);
	}
	else
	{
		text = "<broken>";
	}

	return text;
}

BOOL c_sound_permutation_skip_fraction_cell::HitTest(int row, int column, POINT point, LPRECT rectangle)
{
	return CRect(rectangle).PtInRect(point);
}

BOOL c_sound_permutation_skip_fraction_cell::Edit(int row, int column, CRect rectangle, CPoint point, UINT id, UINT character)
{
	if (!tags_interface::tag_is_read_only(m_tag_index))
	{
		s_sound_permutation_raw_info* raw_info = get_raw_info();

		if (raw_info)
		{
			CStringArray names;

			names.Add(string_id_get_string_const(_string_id_never));
			names.Add(string_id_get_string_const(_string_id_almost_never));
			names.Add(string_id_get_string_const(_string_id_rarely));
			names.Add(string_id_get_string_const(_string_id_somewhat));
			names.Add(string_id_get_string_const(_string_id_often));
			names.Add(string_id_get_string_const(_string_id_always));

			new CInPlaceList(GetGrid(), rectangle, CBS_DROPDOWNLIST, id, row, column, names, raw_info->skip_fraction_name == _string_id_empty_string ? "somewhat" : string_id_get_string_const(raw_info->skip_fraction_name), character);
		}
	}

	return FALSE;
}

BOOL c_sound_permutation_skip_fraction_cell::ValidateEdit(CString text)
{
	s_sound_permutation_raw_info* raw_info = get_raw_info();

	if (raw_info)
	{
		raw_info->skip_fraction_name = string_id_new(text);
	}

	return TRUE;
}

c_ai_dialogue_view::c_ai_dialogue_view() :
	m_ignore_notifications(false)
{
}

c_ai_dialogue_view::~c_ai_dialogue_view()
{
}

BOOL c_ai_dialogue_view::PreCreateWindow(CREATESTRUCT& create_struct)
{
	return CView::PreCreateWindow(create_struct);
}

void c_ai_dialogue_view::OnDraw(CDC* dc)
{
}

BOOL c_ai_dialogue_view::OnPreparePrinting(CPrintInfo* print_info)
{
	return DoPreparePrinting(print_info);
}

void c_ai_dialogue_view::OnBeginPrinting(CDC* dc, CPrintInfo* print_info)
{
}

void c_ai_dialogue_view::OnEndPrinting(CDC* dc, CPrintInfo* print_info)
{
}

void c_ai_dialogue_view::OnInitialUpdate()
{
	CRect rectangle;

	GetClientRect(&rectangle);

	m_grid.Create(rectangle, this, IDC_DIALOGUE_GRID, WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL);
	m_grid.ModifyStyleEx(WS_EX_CLIENTEDGE, 0);
	m_grid.SetWindowPos(NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
	m_grid.SetColumnCount(k_dialogue_column_count);
	m_grid.SetFixedRowCount(1);
	m_grid.GetCell(0, _dialogue_column_category)->SetText("category");
	m_grid.GetCell(0, _dialogue_column_tag_name)->SetText("tag name");
	m_grid.GetCell(0, _dialogue_column_permutation)->SetText("permutation");
	m_grid.GetCell(0, _dialogue_column_play_fraction)->SetText("play fraction");
	m_grid.GetCell(0, _dialogue_column_manual_skip_fraction)->SetText("manual skip fraction");

	rebuild();
}

void c_ai_dialogue_view::OnUpdate(CView* sender, LPARAM hint, CObject* hint_object)
{
	rebuild();
	CView::OnUpdate(sender, hint, hint_object);
}

void c_ai_dialogue_view::OnEditPaste()
{
	m_grid.OnEditPaste();
}

void c_ai_dialogue_view::OnEditCopy()
{
	m_grid.OnEditCopy();
}

BOOL c_ai_dialogue_view::OnFileSave(UINT id)
{
	m_grid.Invalidate();

	return FALSE;
}

void c_ai_dialogue_view::OnSizing(UINT side, LPRECT rectangle)
{
	CView::OnSizing(side, rectangle);

	if (m_grid.GetSafeHwnd())
	{
		CRect client_rectangle;

		GetClientRect(&client_rectangle);
		m_grid.SetWindowPos(NULL, 0, 0, client_rectangle.Width(), client_rectangle.Height(), SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
	}
}

void c_ai_dialogue_view::OnSize(UINT type, int width, int height)
{
	CView::OnSize(type, width, height);

	if (m_grid.GetSafeHwnd())
	{
		m_grid.SetWindowPos(NULL, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
	}
}

void c_ai_dialogue_view::OnSetFocus(CWnd* old_window)
{
	m_grid.SetFocus();
}

void c_ai_dialogue_view::OnDestroy()
{
	std::for_each(m_opened_sounds.begin(), m_opened_sounds.end(), tags_interface::tag_close);
	m_opened_sounds.clear();
	remove_all_sounds();
}

void c_ai_dialogue_view::OnEndLabelEdit(NMHDR* notification, LRESULT* result)
{
	NM_GRIDVIEW* item = (NM_GRIDVIEW*)notification;

	if (item->iColumn == _dialogue_column_play_fraction)
	{
		CGridCellBase* grid_cell = m_grid.GetCell(item->iRow, _dialogue_column_manual_skip_fraction);

		if (dynamic_cast<c_sound_permutation_manual_skip_fraction_cell*>(grid_cell))
		{
			m_grid.InvalidateCellRect(item->iRow, _dialogue_column_manual_skip_fraction);
		}
	}

	c_sound_permutation_field_cell* cell = dynamic_cast<c_sound_permutation_field_cell*>(m_grid.GetCell(item->iRow, _dialogue_column_category));

	if (cell)
	{
		m_ignore_notifications = true;
		tags_interface::tag_set_modified(cell->get_tag_index(), true);
		m_ignore_notifications = false;
		GetDocument()->set_sound_modified(cell->get_tag_index());

		if (m_opened_sounds.insert(cell->get_tag_index()).second)
		{
			tags_interface::tag_add_reference(cell->get_tag_index());
		}
	}

	if (item->iColumn == _dialogue_column_play_fraction)
	{
		int row = item->iRow + 1;

		m_grid.SetSelectedRange(-1, -1, -1, -1, TRUE);
		m_grid.SetFocusCell(CCellID(row, _dialogue_column_permutation));
	}

	CCellRange category_cells(0, 0, m_grid.GetRowCount() - 1, 0);

	m_grid.InvalidateCellRect(category_cells);
	*result = 0;
}

void c_ai_dialogue_view::play(c_sound_permutation_field_cell* cell)
{
	if (m_player.is_playing())
	{
		m_player.stop();
	}

	sound_definition* sound = cell->get_sound();
	s_sound_permutation_raw_info* raw_info = cell->get_raw_info();

	if (sound && raw_info)
	{
		m_player.play(raw_info->samples.address, raw_info->samples.size, sound->sample_rate, sound->encoding, sound->compression);
	}
}

int CALLBACK c_ai_dialogue_view::compare_cells(LPARAM first, LPARAM second, LPARAM user_data)
{
	c_sound_permutation_field_cell* first_cell = (c_sound_permutation_field_cell*)first;
	c_sound_permutation_field_cell* second_cell = (c_sound_permutation_field_cell*)second;

	if (first_cell && second_cell)
	{
		return first_cell->compare(second_cell);
	}

	return 0;
}

void c_ai_dialogue_view::sound_notify_callback(void* user_data, long tag_index, long message)
{
	((c_ai_dialogue_view*)user_data)->sound_notify(tag_index, message);
}

void c_ai_dialogue_view::sound_notify(long tag_index, long message)
{
	if (!m_ignore_notifications)
	{
		if (message == _tag_notify_reloaded)
		{
			remove_sound(tag_index);
			add_sound(true, tag_index);
			m_grid.SortItems(compare_cells, _dialogue_column_permutation, TRUE);
		}

		m_grid.Invalidate();
	}
}

void c_ai_dialogue_view::add_sound(bool is_new, long tag_index)
{
	if (tag_index != NONE && m_sounds.find(tag_index) == m_sounds.end())
	{
		tags_interface::tag_add_notify_callback(tag_index, sound_notify_callback, this);

		sound_definition* sound = (sound_definition*)tag_get(SOUND_DEFINITION_TAG, tag_index);

		for (long pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
		{
			s_sound_pitch_range* pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

			for (long permutation_index = 0; permutation_index < pitch_range->permutations.count; permutation_index++)
			{
				s_sound_permutation* permutation = sound_pitch_range_get_permutation(pitch_range, permutation_index);
				int row = m_grid.InsertRow("");

				if (row != -1)
				{
					CGridCellBase* category_cell = m_grid.GetCell(row, _dialogue_column_category);
					m_grid.SetCell(row, _dialogue_column_category, new c_sound_category_name_cell(this, &m_grid, is_new, tag_index, pitch_range_index, permutation_index));
					category_cell->Release();

					CGridCellBase* tag_name_cell = m_grid.GetCell(row, _dialogue_column_tag_name);
					m_grid.SetCell(row, _dialogue_column_tag_name, new c_sound_tag_name_cell(this, &m_grid, is_new, tag_index, pitch_range_index, permutation_index));
					tag_name_cell->Release();

					CGridCellBase* permutation_cell = m_grid.GetCell(row, _dialogue_column_permutation);
					m_grid.SetCell(row, _dialogue_column_permutation, new c_sound_permutation_name_cell(this, &m_grid, is_new, tag_index, pitch_range_index, permutation_index));
					permutation_cell->Release();

					CGridCellBase* play_fraction_cell = m_grid.GetCell(row, _dialogue_column_play_fraction);
					m_grid.SetCell(row, _dialogue_column_play_fraction, new c_sound_permutation_skip_fraction_cell(&m_grid, is_new, tag_index, pitch_range_index, permutation_index));
					play_fraction_cell->Release();

					CGridCellBase* manual_skip_fraction_cell = m_grid.GetCell(row, _dialogue_column_manual_skip_fraction);
					m_grid.SetCell(row, _dialogue_column_manual_skip_fraction, new c_sound_permutation_manual_skip_fraction_cell(&m_grid, is_new, tag_index, pitch_range_index, permutation_index));
					manual_skip_fraction_cell->Release();
				}
			}
		}

		m_sounds.insert(tag_index);
	}
}

void c_ai_dialogue_view::remove_sound(long tag_index)
{
	long sound = tag_index;

	tags_interface::tag_remove_notify_callback(tag_index, sound_notify_callback, this);
	m_sounds.erase(sound);

	for (int row = m_grid.GetRowCount() - 1; row > 0; row--)
	{
		CGridCellBase* grid_cell = m_grid.GetCell(row, _dialogue_column_category);
		c_sound_permutation_field_cell* cell = dynamic_cast<c_sound_permutation_field_cell*>(grid_cell);

		if (cell && cell->get_tag_index() == tag_index)
		{
			m_grid.DeleteRow(row);
		}
	}
}

void c_ai_dialogue_view::remove_all_sounds()
{
	std::set<long>::const_iterator end = m_sounds.end();

	for (std::set<long>::const_iterator sound = m_sounds.begin(); sound != end; ++sound)
	{
		tags_interface::tag_remove_notify_callback(*sound, sound_notify_callback, this);
	}

	m_sounds.clear();
}

void c_ai_dialogue_view::rebuild()
{
	remove_all_sounds();
	m_grid.SetRowCount(1);

	c_ai_dialogue_document* document = GetDocument();

	for (unsigned long index = 0; index < document->m_sounds.size(); index++)
	{
		long tag_index = document->m_sounds[index];

		add_sound(document->m_new_sounds.find(tag_index) != document->m_new_sounds.end(), tag_index);
	}

	m_grid.AutoSizeColumns(GVS_BOTH);
	m_grid.SortItems(compare_cells, _dialogue_column_permutation, TRUE);
	m_grid.SetFocusCell(1, 0);
}
