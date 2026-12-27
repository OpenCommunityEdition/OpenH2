/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_editing.h"
#include "tool/tags_interface.h"
#include "guerilla/block_dialog.h"
#include "guerilla/child_dialog_layout_manager.h"
#include "guerilla/error_dialog.h"
#include "guerilla/field_custom_dialog.h"
#include "guerilla/field_dialog.h"
#include "guerilla/field_dialog_list.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_import_classes.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_import_windows.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"
#include "guerilla/windows_import_output_generator.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_view.cpp"

enum
{
	TAG_VIEW_FRAME_MARGIN = 36,
	MODIFIED_BLOCK_TIMER_ID = 'tvbr',
	MODIFIED_BLOCK_TIMER_MILLISECONDS = 200
};

/* ---------- types */

class c_tag_view_layout_manager : public c_child_dialog_layout_manager
{
public:
	void handle_custom_field(field_information* field_info, CPoint* position)
	{
		if (field_info->field->type == _field_custom)
		{
			switch (field_info->field->id)
			{
			case 'horz':
				set_layout_to_horizontal();
				break;
			case 'vert':
				set_layout_to_vertical();
				break;
			case 'lynd':
				reset_layout_direction(position);
				break;
			}
		}
	}
};

struct s_window_position
{
	s_window_position(CWnd* window, int x, int y) :
		window(window),
		x(x),
		y(y)
	{
	}

	CWnd* window;
	int x;
	int y;
};

/* a window that does not draw itself for a while */
class c_window_redraw_lock
{
public:
	c_window_redraw_lock(HWND window) :
		m_window(window),
		m_locked(::SendMessage(m_window, WM_SETREDRAW, FALSE, 0) == 0)
	{
	}

	~c_window_redraw_lock()
	{
		unlock();
	}

	void unlock()
	{
		if (m_locked)
		{
			::SendMessage(m_window, WM_SETREDRAW, TRUE, 0);
			::InvalidateRect(m_window, NULL, FALSE);
			m_locked = false;
		}
	}

private:
	HWND m_window;
	bool m_locked;
};

/* ---------- message map */

IMPLEMENT_DYNCREATE(tag_view, CFormView)

BEGIN_MESSAGE_MAP(tag_view, CFormView)
	ON_COMMAND(ID_VIEW_PAGE_DOWN, OnPageDown)
	ON_COMMAND(ID_VIEW_PAGE_UP, OnPageUp)
	ON_COMMAND(ID_VIEW_END, OnEndKey)
	ON_COMMAND(ID_VIEW_HOME, OnHomeKey)
	ON_COMMAND(ID_VIEW_NEXT_TAG, OnNextTag)
	ON_WM_SETFOCUS()
	ON_WM_PAINT()
	ON_UPDATE_COMMAND_UI(ID_EDIT_IMPORT_TAG, OnUpdateEditImportTag)
	ON_COMMAND(ID_EDIT_IMPORT_TAG, OnEditImportTag)
	ON_UPDATE_COMMAND_UI(ID_EDIT_UNDO, OnUpdateEditUndo)
	ON_COMMAND(ID_EDIT_UNDO, OnEditUndo)
	ON_UPDATE_COMMAND_UI(ID_EDIT_REDO, OnUpdateEditRedo)
	ON_COMMAND(ID_EDIT_REDO, OnEditRedo)
	ON_UPDATE_COMMAND_UI(ID_VIEW_SHOW_BLOCK_SIZES, OnUpdateShowBlockSizes)
	ON_COMMAND(ID_VIEW_SHOW_BLOCK_SIZES, OnShowBlockSizes)
	ON_COMMAND(ID_FILE_GET_TAG_REPORT, OnFileGetTagReport)
	ON_COMMAND(ID_EDIT_HOLD_TAG, OnHoldTag)
	ON_COMMAND(ID_EDIT_FETCH_TAG, OnFetchTag)
	ON_WM_TIMER()
	ON_COMMAND(ID_VIEW_NAVIGATE_BACK, OnNavigateBack)
	ON_COMMAND(ID_VIEW_NAVIGATE_FORWARD, OnNavigateForward)
END_MESSAGE_MAP()

/* ---------- code */

tag_view::tag_view() :
	CFormView(tag_view::IDD),
	m_scroll_offset(0, 0),
	m_scroll_size_changed(false)
{
	m_scroll_to_focus = FALSE;
}

tag_view::~tag_view()
{
}

BOOL tag_view_interface::create_children_recursive(field_information* first_field, CWnd* parent, CSize* size, CPoint* position, field_dialog** out_first_field_dialog)
{
	match_assert(THIS_FILE, 149, out_first_field_dialog);

	BOOL success = TRUE;
	c_tag_view_layout_manager layout_manager;
	field_dialog** next_field_dialog = out_first_field_dialog;
	long hide_depth = 0;

	for (; first_field; first_field = first_field->get_next_field())
	{
		unsigned long custom_type = first_field->field->id;

		if (custom_type == 'hide')
		{
			hide_depth++;
		}
		else if (custom_type == 'edih')
		{
			hide_depth--;
		}

		if (hide_depth <= 0)
		{
			CRuntimeClass* dialog_class = field_custom_dialog::get_custom_dialog_class(first_field);

			if (!dialog_class)
			{
				dialog_class = field_dialogs[first_field->field->type];
			}

			layout_manager.handle_custom_field(first_field, position);

			if (dialog_class && !first_field->is_invisible())
			{
				*next_field_dialog = NULL;

				field_dialog* dialog = static_cast<field_dialog*>(dialog_class->CreateObject());
				bool created = false;

				if (dialog && dialog->create(parent, first_field))
				{
					if (dialog->post_create_initialize(this) && dialog->size_recursive(this, position))
					{
						CRect bounds;

						if (dynamic_cast<tag_view_interface*>(parent) == this)
						{
							dialog->m_position_locked = true;
							dialog->m_position = *position;
						}
						dialog->set_field_parent(this);
						dialog->GetClientRect(&bounds);
						bounds.OffsetRect(*position);
						layout_manager.update_position_and_bounds(bounds, size, position);
						*next_field_dialog = dialog;
						next_field_dialog = &dialog->m_next_field_dialog;
						created = true;
					}
					else
					{
						delete dialog;
					}
				}
				if (!created)
				{
					first_field->dialog = NULL;
					if (first_field->field->type != _field_custom)
					{
						success = FALSE;
						break;
					}
				}
			}
		}
	}

	return success;
}

CRect tag_view_interface::get_field_dialog_rect_recursive(field_dialog* first_field_dialog, CWnd* window)
{
	CRect dialog_rect(CPoint(0, 0), CSize(0, 0));

	for (field_dialog* dialog = first_field_dialog; dialog; dialog = dialog->m_next_field_dialog)
	{
		CRect next_dialog_rect;

		dialog->GetWindowRect(&next_dialog_rect);
		window->ScreenToClient(&next_dialog_rect);
		dialog_rect = dialog_rect | next_dialog_rect;
	}

	return dialog_rect;
}

void tag_view_interface::on_child_size_change(field_dialog* child, const CSize& old_size, const CSize& new_size)
{
	const UINT flags = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOOWNERZORDER;
	CWnd* parent = child->GetParent();
	CRect dialog_rect;

	child->GetWindowRect(&dialog_rect);
	parent->ScreenToClient(&dialog_rect);

	int y = dialog_rect.top + new_size.cy;
	std::deque<s_window_position> dialog_positions;
	field_dialog* dialog;

	for (dialog = child->m_next_field_dialog; dialog; dialog = dialog->m_next_field_dialog)
	{
		dialog->GetWindowRect(&dialog_rect);
		parent->ScreenToClient(&dialog_rect);
		if (dialog->m_position_locked)
		{
			dialog->m_position = CPoint(dialog_rect.left, y) + get_scroll_offset();
		}
		dialog_positions.push_back(s_window_position(dialog, dialog_rect.left, y));
		y += dialog_rect.Height();
	}

	HDWP deferred_positions = BeginDeferWindowPos(dialog_positions.size());
	int index = 0;
	int count = dialog_positions.size();

	while (deferred_positions && index < count)
	{
		const s_window_position& position = dialog_positions[index];

		deferred_positions = DeferWindowPos(deferred_positions, position.window->GetSafeHwnd(), NULL, position.x, position.y, 0, 0, flags);
		index++;
	}

	if (deferred_positions)
	{
		EndDeferWindowPos(deferred_positions);
	}
	else
	{
		for (count = dialog_positions.size(); count > 0; count--)
		{
			// the original does this, too, although there is no dialog any more
			dialog->SetWindowPos(NULL, dialog_rect.left, y, 0, 0, flags);
		}
	}

	CWnd* self_window = dynamic_cast<CWnd*>(this);

	match_assert(THIS_FILE, 353, self_window);

	if (parent != self_window)
	{
		if (parent->IsKindOf(RUNTIME_CLASS(field_dialog)))
		{
			field_dialog* parent_dialog = static_cast<field_dialog*>(parent);
			CRect parent_rect;
			CRect new_rect;

			parent_dialog->GetWindowRect(&parent_rect);
			parent_dialog->set_height(y);
			parent_dialog->GetWindowRect(&new_rect);
			on_child_size_change(parent_dialog, parent_rect.Size(), new_rect.Size());
		}
	}
	else
	{
		resize_self_on_child_size_change(old_size, new_size);
	}
}

void tag_view::resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size)
{
	if (!m_scroll_size_changed)
	{
		m_scroll_size = GetTotalSize();
		Invalidate(FALSE);
	}
	m_scroll_size += new_size - old_size;
	m_scroll_size_changed = true;
}

BOOL tag_view::is_field_dialog_visible(field_dialog* dialog)
{
	CRect dialog_rect;
	CRect client_rect;
	CRect result_rect;

	dialog->GetWindowRect(&dialog_rect);
	GetWindowRect(&client_rect);

	return !dialog_rect.IsRectEmpty() && result_rect.IntersectRect(&dialog_rect, &client_rect);
}

CPoint tag_view::get_scroll_offset()
{
	return m_scroll_offset;
}

/* The first document of its template gets the corner of the window. */
static inline BOOL is_only_document(CDocument* document)
{
	CDocTemplate* document_template = document->GetDocTemplate();
	POSITION pos = document_template->GetFirstDocPosition();

	return document_template->GetNextDoc(pos) == document && !pos;
}

void tag_view::OnInitialUpdate()
{
	CFrameWnd* frame = GetParentFrame();
	BOOL success;

	{
		c_window_redraw_lock update_lock(GetSafeHwnd());
		CSize total_size;
		CPoint position(0, 0);

		success = create_children_recursive(GetDocument()->m_tag_information.get_first_field(), this, &total_size, &position, &m_first_field_dialog);
		SetScrollSizes(MM_TEXT, total_size);
		CFormView::OnInitialUpdate();

		if (!guerilla.is_loading_workspace())
		{
			tag_document* document = GetDocument();
			CSize base_size;
			CSize frame_size;
			CSize view_offset;
			CRect base_bounds;
			CRect frame_bounds;
			CRect view_bounds;
			WINDOWPLACEMENT placement;

			frame->GetParent()->GetClientRect(&base_bounds);
			base_size = base_bounds.Size();
			frame->GetWindowRect(&frame_bounds);
			frame->GetParent()->ScreenToClient(&frame_bounds);
			frame_size = frame_bounds.Size();
			GetWindowRect(&view_bounds);
			view_offset = frame_size - view_bounds.Size();
			frame->GetWindowPlacement(&placement);

			if (is_only_document(document))
			{
				placement.rcNormalPosition.left = 0;
				placement.rcNormalPosition.top = 0;
			}
			placement.rcNormalPosition.right = placement.rcNormalPosition.left + MIN(total_size.cx + view_offset.cx + TAG_VIEW_FRAME_MARGIN, base_size.cx - placement.rcNormalPosition.left);
			placement.rcNormalPosition.bottom = placement.rcNormalPosition.top + MIN(total_size.cy + view_offset.cy + TAG_VIEW_FRAME_MARGIN, base_size.cy - placement.rcNormalPosition.top);
			frame->SetWindowPlacement(&placement);
			if (!guerilla.is_loading_workspace())
			{
				document->synchronize_block_states(FALSE);
			}
		}

		if (frame->IsKindOf(RUNTIME_CLASS(tag_frame)))
		{
			static_cast<tag_frame*>(frame)->toggle_split();
		}

		if (!success)
		{
			field_dialog* dialog = m_first_field_dialog;

			m_first_field_dialog = NULL;
			while (dialog)
			{
				field_dialog* old_dialog = dialog;

				dialog = dialog->m_next_field_dialog;
				old_dialog->DestroyWindow();
			}
			errors_clear();
			MessageBox("Guerilla ran out of Windows resources to display tag data; try closing some tags.");
		}
	}

	RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

BOOL tag_view::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
{
	if (CFormView::OnCmdMsg(id, code, extra, handler_info) ||
		GetParentFrame()->CCmdTarget::OnCmdMsg(id, code, extra, handler_info))
	{
		return TRUE;
	}

	return FALSE;
}

BOOL tag_view::PreTranslateMessage(MSG* message)
{
	// the extra buttons of the mouse
	if (message->message == WM_XBUTTONUP)
	{
		UINT button = HIWORD(message->wParam);

		if (button == XBUTTON1)
		{
			OnNavigateBack();
			return TRUE;
		}
		else if (button == XBUTTON2)
		{
			OnNavigateForward();
			return TRUE;
		}
	}

	return FALSE;
}

BOOL tag_view::OnScroll(UINT scroll_code, UINT position, BOOL do_scroll)
{
	// the message has only 16 bits for the position
	if (HIBYTE(scroll_code) == SB_THUMBTRACK)
	{
		SCROLLINFO si;

		if (GetScrollInfo(SB_VERT, &si))
		{
			position = si.nTrackPos;
		}
	}

	return CFormView::OnScroll(scroll_code, position, do_scroll);
}

/* as in MFC, but the offset is kept */
BOOL tag_view::OnScrollBy(CSize scroll_size, BOOL do_scroll)
{
	int old_x, x;
	int old_y, y;
	CScrollBar* scroll_bar;
	DWORD style = GetStyle();

	scroll_bar = GetScrollBarCtrl(SB_VERT);
	if ((scroll_bar != NULL && !scroll_bar->IsWindowEnabled()) || (scroll_bar == NULL && !(style & WS_VSCROLL)))
	{
		scroll_size.cy = 0;
	}
	scroll_bar = GetScrollBarCtrl(SB_HORZ);
	if ((scroll_bar != NULL && !scroll_bar->IsWindowEnabled()) || (scroll_bar == NULL && !(style & WS_HSCROLL)))
	{
		scroll_size.cx = 0;
	}

	old_x = x = GetScrollPos(SB_HORZ);

	int maximum_x = GetScrollLimit(SB_HORZ);

	x += scroll_size.cx;
	if (x < 0)
	{
		x = 0;
	}
	else if (x > maximum_x)
	{
		x = maximum_x;
	}

	old_y = y = GetScrollPos(SB_VERT);

	int maximum_y = GetScrollLimit(SB_VERT);

	y += scroll_size.cy;
	if (y < 0)
	{
		y = 0;
	}
	else if (y > maximum_y)
	{
		y = maximum_y;
	}

	if (x == old_x && y == old_y)
	{
		return FALSE;
	}

	if (do_scroll)
	{
		m_scroll_offset = CPoint(x, y);
		ScrollWindow(-(x - old_x), -(y - old_y));
		if (x != old_x)
		{
			SetScrollPos(SB_HORZ, x);
		}
		if (y != old_y)
		{
			SetScrollPos(SB_VERT, y);
		}
	}

	return TRUE;
}

void tag_view::OnNextTag()
{
	static_cast<CMDIChildWnd*>(GetParentFrame())->GetMDIFrame()->MDINext();
}

void tag_view::OnPageDown()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y += scroll_info.nPage;
	ScrollToPosition(p);
}

void tag_view::OnPageUp()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y -= scroll_info.nPage;
	ScrollToPosition(p);
}

void tag_view::OnHomeKey()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint position = GetScrollPosition();

	position.y = scroll_info.nMin;
	ScrollToPosition(position);
}

void tag_view::OnEndKey()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint position = GetScrollPosition();

	position.y = scroll_info.nMax;
	ScrollToPosition(position);
}

void tag_view::OnFocusChange(CWnd* window)
{
	if (m_scroll_to_focus)
	{
		CRect view_bounds;
		CRect control_bounds;
		SCROLLINFO scroll_info;

		GetWindowRect(&view_bounds);
		window->GetWindowRect(&control_bounds);
		GetScrollInfo(SB_VERT, &scroll_info);

		CPoint p = GetScrollPosition();

		if (control_bounds.top < view_bounds.top || control_bounds.bottom > view_bounds.bottom)
		{
			p.y += control_bounds.top - view_bounds.top;
			ScrollToPosition(p);
		}
	}
	else
	{
		m_scroll_to_focus = TRUE;
	}
}

void tag_view::OnSetFocus(CWnd* old_window)
{
	CFormView::OnSetFocus(old_window);
	path_set_relative_path(GetDocument()->GetPathName());
}

void tag_view::OnPaint()
{
	if (m_scroll_size_changed)
	{
		SetScrollSizes(MM_TEXT, m_scroll_size);
		m_scroll_size_changed = false;
	}

	CPaintDC dc(this);
	CRect rect;

	GetClientRect(&rect);

	CBrush brush;

	brush.Attach(GetSysColorBrush(COLOR_BTNFACE));
	dc.FillRect(rect, &brush);
}

void tag_view::OnUpdateEditImportTag(CCmdUI* command_ui)
{
	tag_document* doc = GetDocument();

	match_assert(THIS_FILE, 713, doc->IsKindOf(RUNTIME_CLASS(tag_document)));
	command_ui->Enable(tag_has_import_class(doc->m_tag_information.get_group_tag()));
}

void tag_view::OnEditImportTag()
{
	tag_document* doc = GetDocument();

	match_assert(THIS_FILE, 722, doc->IsKindOf(RUNTIME_CLASS(tag_document)));

	if (tag_has_import_class(doc->m_tag_information.get_group_tag()))
	{
		tag_import_options_dialog dlg(doc->m_tag_information.get_group_tag(), doc->m_tag_information.get_name());

		dlg.DoModal();
	}
}

void tag_view::OnUpdateEditUndo(CCmdUI* command_ui)
{
	command_ui->Enable(GetDocument()->can_undo());
}

void tag_view::OnEditUndo()
{
	tag_document* document = GetDocument();

	if (document->can_undo())
	{
		document->undo();
	}
}

void tag_view::OnUpdateEditRedo(CCmdUI* command_ui)
{
	command_ui->Enable(GetDocument()->can_redo());
}

void tag_view::OnEditRedo()
{
	tag_document* document = GetDocument();

	if (document->can_redo())
	{
		document->redo();
	}
}

void tag_view::OnUpdateShowBlockSizes(CCmdUI* command_ui)
{
	command_ui->SetCheck(block_dialog::g_show_block_sizes);
}

void tag_view::OnShowBlockSizes()
{
	block_dialog::g_show_block_sizes = !block_dialog::g_show_block_sizes;

	tag_document* document = GetDocument();

	document->reset_title();
	document->synchronize_block_states(FALSE);
}

void tag_view::OnFileGetTagReport()
{
	tag_document* document = GetDocument();

	if (document->SaveModified())
	{
		windows_import_output_generator error_output;
		CString command;

		command.Format("tag-file-report \"%s.%s\"", document->m_tag_information.get_name(), document->m_tag_information.get_group()->name);
		error_output.set_header(command);
		import_command_begin();
		import_command_exec(command, false, &error_output);
		import_command_end();

		if (!error_output.m_output.IsEmpty())
		{
			error_dialog dlg(IDD_TOOL_OUTPUT);

			dlg.message = error_output.m_output;
			dlg.DoModal();
		}
	}
}

void tag_view::OnHoldTag()
{
	tags_interface::tag_hold(GetDocument()->m_tag_information.get_tag_index());
}

void tag_view::OnFetchTag()
{
	tags_interface::tag_fetch(GetDocument()->m_tag_information.get_tag_index());
}

/* the fields that are an index into this block show the name of the element */
void tag_view::update_block_index_fields(tag_block_definition const* block_definition, long element_index, field_information* parent, field_information* first_field)
{
	for (field_information* field_info = first_field; field_info; field_info = field_info->get_next_field())
	{
		field_dialog* dialog = field_info->dialog;

		if (dialog && field_info->address)
		{
			long type = field_info->field->type;

			if (type == _field_block)
			{
				if (dialog->is_visible())
				{
					block_information* block_info = static_cast<block_information*>(field_info);
					block_dialog* dialog_of_block = static_cast<block_dialog*>(dialog);

					if (dialog_of_block->m_expanded)
					{
						update_block_index_fields(block_definition, element_index, field_info, block_info->get_first_child_field());
					}
					if (block_info->block_name_uses_block_index())
					{
						dialog_of_block->refresh_block_list();
					}
				}
			}
			else if (type == _field_short_block_index || type == _field_short_block_index_custom_search || type == _field_long_block_index || type == _field_long_block_index_custom_search)
			{
				if (field_info->is_block_name() ||
					(tag_field_matches_block_definition(field_info->field, block_definition) && element_index == tag_field_get_block_index(field_info->field, field_info->address)))
				{
					if (dialog->is_visible())
					{
						dialog->update(FALSE);
					}
				}
			}
		}
	}
}

void tag_view::update_modified_block()
{
	if (m_modified_block.valid())
	{
		c_window_redraw_lock update_lock(m_hWnd);
		field_information* first_field = GetDocument()->m_tag_information.get_first_field();

		if (first_field)
		{
			update_block_index_fields(m_modified_block.definition, m_modified_block.element_index, NULL, first_field);
		}
	}
	m_modified_block = s_modified_block();
}

void tag_view::OnTimer(UINT timer_id)
{
	if (timer_id == MODIFIED_BLOCK_TIMER_ID)
	{
		update_modified_block();
	}
	else
	{
		Default();
	}
}

void tag_view::on_block_element_modified(tag_block* block, long element_index)
{
	tag_block_definition const* block_definition = block->definition;

	if (m_modified_block != s_modified_block(block_definition, element_index) && m_modified_block.valid())
	{
		KillTimer(MODIFIED_BLOCK_TIMER_ID);
		update_modified_block();
	}

	SetTimer(MODIFIED_BLOCK_TIMER_ID, MODIFIED_BLOCK_TIMER_MILLISECONDS, NULL);
	m_modified_block = s_modified_block(block_definition, element_index);
}

tag_view::navigation_focus_ptr tag_view::get_navigation_focus()
{
	navigation_focus_ptr navigation_focus(new s_navigation_focus);

	GetDocument()->m_tag_information.get_first_field()->save_block_states(navigation_focus->block_states, s_navigation_focus::MAXIMUM_BLOCK_STATES);

	CWnd* focus_window = GetFocus();

	navigation_focus->focus_window = focus_window;

	CWnd* window = focus_window;

	while (window && !window->IsKindOf(RUNTIME_CLASS(field_dialog)))
	{
		window = window->GetParent();
	}
	navigation_focus->focus_dialog = static_cast<field_dialog*>(window);

	return navigation_focus;
}

void tag_view::set_navigation_focus(navigation_focus_ptr focus)
{
	if (focus.get())
	{
		if (focus->focus_dialog)
		{
			focus->focus_dialog->GotoDlgCtrl(focus->focus_window);
		}
		else if (focus->focus_window)
		{
			focus->focus_window->SetFocus();
			OnFocusChange(focus->focus_window);
		}

		tag_document* document = GetDocument();

		document->m_tag_information.get_first_field()->restore_block_states(focus->block_states, s_navigation_focus::MAXIMUM_BLOCK_STATES);
		document->synchronize_block_states(FALSE);
	}
}

void tag_view::OnNavigateBack()
{
	if (!m_back_stack.empty())
	{
		navigation_focus_ptr current_navigation_focus = get_navigation_focus();

		m_forward_stack.push_back(current_navigation_focus);
		current_navigation_focus = m_back_stack.back();
		m_back_stack.pop_back();
		set_navigation_focus(current_navigation_focus);
	}
}

void tag_view::OnNavigateForward()
{
	if (!m_forward_stack.empty())
	{
		navigation_focus_ptr current_navigation_focus = get_navigation_focus();

		m_back_stack.push_back(current_navigation_focus);
		current_navigation_focus = m_forward_stack.back();
		m_forward_stack.pop_back();
		set_navigation_focus(current_navigation_focus);
	}
}

void tag_view::save_undo_state()
{
	m_forward_stack.clear();
	m_back_stack.push_back(get_navigation_focus());
}
