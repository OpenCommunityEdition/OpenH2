/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_editing.h"
#include "tool/tags_interface.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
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

/* DEBUG_NEW and the assertions of MFC pass the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_view.cpp";

#define SOURCE_FILE ".\\tag_view.cpp"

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

struct s_field_dialog_position
{
	CWnd* window;
	CPoint position;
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

/* ---------- prototypes */

// the name is a guess: false for the blocks that the tools of 2007 do not show, and what is in them
bool field_information_is_visible(field_information* field_info);

static bool is_only_document(CDocument* document);

/* ---------- message map */

#define new match_debug_new(76)
IMPLEMENT_DYNCREATE(tag_view, CFormView)
#undef new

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
	m_modified_block(std::make_pair(NONE, static_cast<tag_block_definition*>(NULL))),
	m_scroll_size_changed(false)
{
	m_scroll_to_focus = FALSE;
}

tag_view::~tag_view()
{
}

CRect tag_view_interface::get_field_dialog_rect_recursive(field_dialog* first_field_dialog, CWnd* window)
{
	CRect dialog_rect(CPoint(0, 0), CSize(0, 0));

	for (field_dialog* dialog = first_field_dialog; dialog; dialog = dialog->m_next_field_dialog)
	{
		CRect result_rect;
		CRect next_dialog_rect;

		dialog->GetWindowRect(next_dialog_rect);
		window->ScreenToClient(next_dialog_rect);
		result_rect.UnionRect(dialog_rect, next_dialog_rect);
		dialog_rect = result_rect;
	}

	return dialog_rect;
}

BOOL tag_view_interface::create_children_recursive(field_information* first_field, CWnd* parent, CSize* size, CPoint* position, field_dialog** out_first_field_dialog)
{
	match_assert(SOURCE_FILE, 155, out_first_field_dialog);

	BOOL success = TRUE;
	c_tag_view_layout_manager layout_manager;
	field_dialog** next_field_dialog = out_first_field_dialog;
	long hide_depth = 0;

	while (first_field)
	{
		if (first_field->field->id == 'hide')
		{
			hide_depth++;
		}
		else if (first_field->field->id == 'edih')
		{
			hide_depth--;
		}

		if (hide_depth <= 0 && field_information_is_visible(first_field))
		{
			CRuntimeClass* dialog_class = field_custom_dialog::get_custom_dialog_class(first_field);

			if (!dialog_class)
			{
				dialog_class = field_dialogs[first_field->field->type];
			}

			layout_manager.handle_custom_field(first_field, position);

			if (dialog_class)
			{
				match_afx_assert(THIS_FILE, 187, dialog_class->IsDerivedFrom(RUNTIME_CLASS(field_dialog)));

				if (!first_field->is_invisible())
				{
					*next_field_dialog = NULL;

					field_dialog* dialog = static_cast<field_dialog*>(dialog_class->CreateObject());

					if (dialog && dialog->create(parent, first_field))
					{
						bool created = dialog->post_create_initialize(this) != 0;

						created = created && dialog->size_recursive(this, position);
						if (created)
						{
							if (dynamic_cast<tag_view_interface*>(parent) == this)
							{
								dialog->m_position_locked = true;
								dialog->m_position = *position;
							}
							dialog->set_field_parent(this);

							CRect bounds;

							dialog->GetClientRect(&bounds);
							bounds += *position;
							layout_manager.update_position_and_bounds(bounds, size, position);
							*next_field_dialog = dialog;
							next_field_dialog = &dialog->m_next_field_dialog;
						}
						else
						{
							delete dialog;
							dialog = NULL;
						}
					}
					else
					{
						dialog = NULL;
					}

					if (!dialog)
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
			else
			{
				match_afx_assert(THIS_FILE, 255, !first_field->dialog);
			}
		}

		first_field = first_field->get_next_field();
	}

	return success;
}

BOOL tag_view::is_field_dialog_visible(field_dialog* dialog)
{
	CRect dialog_rect;

	dialog->GetWindowRect(dialog_rect);

	CRect client_rect;

	GetWindowRect(client_rect);

	CRect result_rect;

	return !dialog_rect.IsRectEmpty() && result_rect.IntersectRect(dialog_rect, client_rect);
}

/* An empty function that nothing calls stands here; its class and its name are guesses. */
void tag_view_interface::unused()
{
}

void tag_view_interface::on_child_size_change(field_dialog* child, const CSize& old_size, const CSize& new_size)
{
	CWnd* parent = child->GetParent();
	CRect dialog_rect;

	child->GetWindowRect(dialog_rect);
	parent->ScreenToClient(dialog_rect);

	int y = dialog_rect.top + new_size.cy;
	std::deque<s_field_dialog_position> dialog_positions;
	field_dialog* dialog;

	for (dialog = child->m_next_field_dialog; dialog; dialog = dialog->m_next_field_dialog)
	{
		dialog->GetWindowRect(dialog_rect);
		parent->ScreenToClient(dialog_rect);
		if (dialog->m_position_locked)
		{
			dialog->m_position = CPoint(dialog_rect.left, y) + get_scroll_offset();
		}

		s_field_dialog_position next_dialog_position = { dialog, CPoint(dialog_rect.left, y) };

		dialog_positions.push_back(next_dialog_position);
		y += dialog_rect.bottom - dialog_rect.top;
	}

	HDWP deferred_positions = BeginDeferWindowPos(dialog_positions.size());

	for (int index = 0, count = dialog_positions.size(); deferred_positions && index < count; index++)
	{
		const s_field_dialog_position& position = dialog_positions[index];

		deferred_positions = DeferWindowPos(
			deferred_positions,
			position.window->GetSafeHwnd(),
			NULL,
			position.position.x,
			position.position.y,
			0,
			0,
			SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOOWNERZORDER);
	}

	if (deferred_positions)
	{
		EndDeferWindowPos(deferred_positions);
	}
	else
	{
		for (int index = 0, count = dialog_positions.size(); index < count; index++)
		{
			// the original tests the dialog of the loop above, which is always NULL here
			if (dialog)
			{
				dialog->SetWindowPos(NULL, dialog_rect.left, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOOWNERZORDER);
			}
		}
	}

	CWnd* self_window = dynamic_cast<CWnd*>(this);

	match_assert(SOURCE_FILE, 361, self_window);

	if (parent != self_window)
	{
		if (parent->IsKindOf(RUNTIME_CLASS(field_dialog)))
		{
			CRect parent_rect;

			parent->GetWindowRect(parent_rect);
			static_cast<field_dialog*>(parent)->set_height(y);

			CRect new_rect;

			parent->GetWindowRect(new_rect);
			on_child_size_change(static_cast<field_dialog*>(parent), parent_rect.Size(), new_rect.Size());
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

void tag_view::OnTimer(UINT timer_id)
{
	if (timer_id == MODIFIED_BLOCK_TIMER_ID)
	{
		update_modified_block();
	}
	else
	{
		CFormView::OnTimer(timer_id);
	}
}

void tag_view::on_block_element_modified(tag_block* block, long element_index)
{
	modified_block current_change = std::make_pair(element_index, block->definition);

	if (m_modified_block != current_change && m_modified_block.first != NONE && m_modified_block.second)
	{
		KillTimer(MODIFIED_BLOCK_TIMER_ID);
		update_modified_block();
	}

	SetTimer(MODIFIED_BLOCK_TIMER_ID, MODIFIED_BLOCK_TIMER_MILLISECONDS, NULL);
	m_modified_block = current_change;
}

/* The program has std::make_pair<int, tag_block_definition*> twice under two names: the constructor calls one, update_modified_block this one (0x4b5dc0).
   That it is inline shows its place among the templates. What it was called is not known, the name is ours. */
inline std::pair<int, tag_block_definition*> make_modified_block(int element_index, tag_block_definition* block_definition)
{
	return std::pair<int, tag_block_definition*>(element_index, block_definition);
}

void tag_view::update_modified_block()
{
	if (m_modified_block.first != NONE && m_modified_block.second)
	{
		c_window_redraw_lock update_lock(*this);
		field_information* first_field = GetDocument()->m_tag_information.get_first_field();

		if (first_field)
		{
			update_block_index_fields(m_modified_block.second, m_modified_block.first, NULL, first_field);
		}
	}
	m_modified_block = make_modified_block(NONE, static_cast<tag_block_definition*>(NULL));
}

/* the fields that are an index into this block show the name of the element */
void tag_view::update_block_index_fields(tag_block_definition const* block_definition, long element_index, field_information* parent, field_information* first_field)
{
	while (first_field)
	{
		field_dialog* dialog = first_field->dialog;

		if (dialog && first_field->address)
		{
			if (first_field->field->type == _field_block)
			{
				if (dialog->is_visible())
				{
					if (static_cast<block_dialog*>(dialog)->m_expanded)
					{
						block_information* block_info = static_cast<block_information*>(first_field);

						update_block_index_fields(block_definition, element_index, block_info, block_info->get_first_child_field());
					}
					if (static_cast<block_information*>(first_field)->block_name_uses_block_index())
					{
						static_cast<block_dialog*>(dialog)->refresh_block_list();
					}
				}
			}
			else if (first_field->field->type == _field_short_block_index ||
				first_field->field->type == _field_short_block_index_custom_search ||
				first_field->field->type == _field_long_block_index ||
				first_field->field->type == _field_long_block_index_custom_search)
			{
				if (first_field->is_block_name() ||
					(tag_field_matches_block_definition(first_field->field, block_definition) && element_index == tag_field_get_block_index(first_field->field, first_field->address)))
				{
					if (dialog->is_visible())
					{
						dialog->update(FALSE);
					}
				}
			}
		}

		first_field = first_field->get_next_field();
	}
}

void tag_view::OnInitialUpdate()
{
	CFrameWnd* frame = GetParentFrame();
	c_window_redraw_lock update_lock(*this);
	CPoint position(0, 0);
	CSize total_size;
	BOOL success = create_children_recursive(GetDocument()->m_tag_information.get_first_field(), this, &total_size, &position, &m_first_field_dialog);

	SetScrollSizes(MM_TEXT, total_size);
	CFormView::OnInitialUpdate();

	if (!guerilla.m_loading_workspace)
	{
		tag_document* document = GetDocument();
		CRect base_bounds;
		CSize base_size;
		CRect frame_bounds;
		CSize frame_size;
		CRect view_bounds;
		CSize view_size;
		CSize view_offset;
		WINDOWPLACEMENT placement;

		frame->GetParent()->GetClientRect(base_bounds);
		base_size = base_bounds.Size();
		frame->GetWindowRect(frame_bounds);
		frame->GetParent()->ScreenToClient(frame_bounds);
		frame_size = frame_bounds.Size();
		GetWindowRect(view_bounds);
		view_size = view_bounds.Size();
		view_offset = frame_size - view_size;
		frame->GetWindowPlacement(&placement);

		if (is_only_document(document))
		{
			placement.rcNormalPosition.left = 0;
			placement.rcNormalPosition.top = 0;
		}
		placement.rcNormalPosition.right = placement.rcNormalPosition.left + MIN(total_size.cx + view_offset.cx + TAG_VIEW_FRAME_MARGIN, base_size.cx - placement.rcNormalPosition.left);
		placement.rcNormalPosition.bottom = placement.rcNormalPosition.top + MIN(total_size.cy + view_offset.cy + TAG_VIEW_FRAME_MARGIN, base_size.cy - placement.rcNormalPosition.top);
		frame->SetWindowPlacement(&placement);
		if (!guerilla.m_loading_workspace)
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
		MessageBox(c_string_resource(558).c_str());
		frame->CloseWindow();
		return;
	}

	ShowWindow(SW_MINIMIZE);
	ShowWindow(SW_RESTORE);
	RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
	if (g_display_bitmap_only)
	{
		frame->ShowWindow(SW_MINIMIZE);
	}
}

/* The first document of its template gets the corner of the window. */
static bool is_only_document(CDocument* document)
{
	bool result = false;
	CDocTemplate* document_template = document->GetDocTemplate();
	POSITION pos = document_template->GetFirstDocPosition();
	CDocument* first_document = document_template->GetNextDoc(pos);

	return first_document == document && !pos;
}

void tag_view::OnPageUp()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y -= scroll_info.nPage;
	ScrollToPosition(p);
}

void tag_view::OnPageDown()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y += scroll_info.nPage;
	ScrollToPosition(p);
}

void tag_view::OnHomeKey()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y = scroll_info.nMin;
	ScrollToPosition(p);
}

void tag_view::OnEndKey()
{
	SCROLLINFO scroll_info;

	GetScrollInfo(SB_VERT, &scroll_info);

	CPoint p = GetScrollPosition();

	p.y = scroll_info.nMax;
	ScrollToPosition(p);
}

void tag_view::OnNextTag()
{
	static_cast<CMDIChildWnd*>(GetParentFrame())->GetMDIFrame()->MDINext();
}

void tag_view::OnFocusChange(CWnd* window)
{
	if (m_scroll_to_focus)
	{
		CRect control_bounds;
		CRect view_bounds;
		SCROLLINFO scroll_info;

		GetWindowRect(view_bounds);
		window->GetWindowRect(control_bounds);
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

/* Nothing in the program calls this; the name is a guess. */
void tag_view::reset_scroll_to_focus()
{
	m_scroll_to_focus = FALSE;
}

void tag_view::OnSetFocus(CWnd* old_window)
{
	CFormView::OnSetFocus(old_window);
	path_set_relative_path(c_string_converter(CFormView::GetDocument()->GetPathName()).get_wide());

	tag_document* document = GetDocument();

	architect_set_override_directory(document->m_tag_information.root_directory);
	architect_set_root_directory(document->m_tag_information.root_directory);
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
	dc.FillRect(&rect, &brush);
}

void tag_view::OnUpdateEditImportTag(CCmdUI* command_ui)
{
	tag_document* doc = static_cast<tag_document*>(CFormView::GetDocument());

	match_assert(SOURCE_FILE, 742, doc->IsKindOf(RUNTIME_CLASS(tag_document)));

	tag_information* tag_info = &doc->m_tag_information;

	command_ui->Enable(tag_has_import_class(tag_info->get_group_tag()));
}

void tag_view::OnEditImportTag()
{
	tag_document* doc = static_cast<tag_document*>(CFormView::GetDocument());

	match_assert(SOURCE_FILE, 751, doc->IsKindOf(RUNTIME_CLASS(tag_document)));

	tag_information* tag_info = &doc->m_tag_information;

	if (tag_has_import_class(tag_info->get_group_tag()))
	{
		tag_import_options_dialog dlg(tag_info->get_group_tag(), tag_info->get_name());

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

	POSITION documents = guerilla.tag_template->GetFirstDocPosition();

	while (documents)
	{
		tag_document* document = static_cast<tag_document*>(guerilla.tag_template->GetNextDoc(documents));

		document->reset_title();
		document->synchronize_block_states(FALSE);
	}
}

void tag_view::OnFileGetTagReport()
{
	tag_document* document = GetDocument();

	if (document->SaveModified())
	{
		windows_import_output_generator error_output;
		CString command;

		command.Format(
			_T("%s \"%s.%s\""),
			c_string_resource(559).c_str(),
			c_string_resource(document->m_tag_information.get_name()).c_str(),
			c_string_resource(document->m_tag_information.get_group()->name).c_str());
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
	tag_document* document = GetDocument();

	tags_interface::tag_hold(document->m_tag_information.tag_index);
}

void tag_view::OnFetchTag()
{
	tag_document* document = GetDocument();

	tags_interface::tag_fetch(document->m_tag_information.tag_index);
}

BOOL tag_view::OnCmdMsg(UINT id, int code, void* extra, AFX_CMDHANDLERINFO* handler_info)
{
	return CFormView::OnCmdMsg(id, code, extra, handler_info) || GetParentFrame()->CCmdTarget::OnCmdMsg(id, code, extra, handler_info);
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
		else
		{
			return FALSE;
		}
	}

	return FALSE;
}

void tag_view::OnNavigateBack()
{
	if (m_back_stack.size())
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
	if (m_forward_stack.size())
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

tag_view::navigation_focus_ptr tag_view::get_navigation_focus()
{
	navigation_focus_ptr navigation_focus(match_debug_new(927) s_navigation_focus);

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

	return;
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
		m_scroll_offset.x = x;
		m_scroll_offset.y = y;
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

CPoint tag_view::get_scroll_offset()
{
	return m_scroll_offset;
}
