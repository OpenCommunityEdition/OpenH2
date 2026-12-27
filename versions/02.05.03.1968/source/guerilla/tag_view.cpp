/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "guerilla/block_dialog.h"
#include "guerilla/child_dialog_layout_manager.h"
#include "guerilla/error_dialog.h"
#include "guerilla/field_custom_dialog.h"
#include "guerilla/field_dialog.h"
#include "guerilla/field_dialog_list.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_import_definitions.h"
#include "guerilla/tag_import_options_dialog.h"
#include "guerilla/tag_import_windows.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_view.h"
#include "guerilla/windows_import_output_generator.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "tag_view.cpp"

enum
{
	TAG_VIEW_FRAME_MARGIN = 36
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
END_MESSAGE_MAP()

/* ---------- code */

tag_view::tag_view() :
	CFormView(tag_view::IDD),
	m_size(0, 0),
	m_scroll_to_focus(FALSE)
{
}

tag_view::~tag_view()
{
}

BOOL tag_view_interface::create_children_recursive(field_information* first_field, CWnd* parent, CSize* size, CPoint* position, field_dialog** out_first_field_dialog)
{
	match_assert(THIS_FILE, 116, out_first_field_dialog);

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
				field_dialog* dialog = static_cast<field_dialog*>(dialog_class->CreateObject());

				if (dialog &&
					dialog->create(parent, first_field) &&
					dialog->post_create_initialize(this) &&
					dialog->size_recursive(this, position))
				{
					CRect bounds;

					dialog->set_field_parent(this);
					dialog->GetWindowRect(&bounds);
					parent->ScreenToClient(&bounds);
					layout_manager.update_position_and_bounds(bounds, size, position);
					*next_field_dialog = dialog;
					next_field_dialog = &dialog->m_next_field_dialog;
				}
				else if (first_field->field->type != _field_custom)
				{
					success = FALSE;
					break;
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
	int height_change = new_size.cy - old_size.cy;
	CWnd* parent = child->GetParent();

	for (field_dialog* dialog = child->m_next_field_dialog; dialog; dialog = dialog->m_next_field_dialog)
	{
		CRect dialog_rect;

		dialog->GetWindowRect(&dialog_rect);
		parent->ScreenToClient(&dialog_rect);
		dialog->SetWindowPos(NULL, dialog_rect.left, dialog_rect.top + height_change, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOOWNERZORDER);
	}

	CWnd* self_window = dynamic_cast<CWnd*>(this);

	match_assert(THIS_FILE, 225, self_window);

	if (parent != self_window)
	{
		if (parent->IsKindOf(RUNTIME_CLASS(field_dialog)))
		{
			CRect parent_rect;
			CRect new_rect;

			parent->GetWindowRect(&parent_rect);
			parent->SetWindowPos(NULL, 0, 0, parent_rect.Width(), parent_rect.Height() + height_change, SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER);
			parent->GetWindowRect(&new_rect);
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
	SetScrollSizes(MM_TEXT, GetTotalSize() - old_size + new_size);
}

void tag_view::OnInitialUpdate()
{
	CPoint position(0, 0);
	BOOL success = create_children_recursive(GetDocument()->m_tag_information.get_first_field(), this, &m_size, &position, &m_first_field_dialog);

	SetScrollSizes(MM_TEXT, m_size);
	CFormView::OnInitialUpdate();

	CFrameWnd* frame = GetParentFrame();
	CRect base_bounds;

	frame->GetParent()->GetClientRect(&base_bounds);

	CSize base_size = base_bounds.Size();
	CRect frame_bounds;

	frame->GetWindowRect(&frame_bounds);
	frame->GetParent()->ScreenToClient(&frame_bounds);

	CSize frame_size = frame_bounds.Size();
	CRect view_bounds;

	GetWindowRect(&view_bounds);

	CSize view_size = view_bounds.Size();
	CSize view_offset = frame_size - view_size;
	WINDOWPLACEMENT placement;

	frame->GetWindowPlacement(&placement);
	placement.rcNormalPosition.right = placement.rcNormalPosition.left + MIN(m_size.cx + view_offset.cx + TAG_VIEW_FRAME_MARGIN, base_size.cx - placement.rcNormalPosition.left);
	placement.rcNormalPosition.bottom = placement.rcNormalPosition.top + MIN(m_size.cy + view_offset.cy + TAG_VIEW_FRAME_MARGIN, base_size.cy - placement.rcNormalPosition.top);
	frame->SetWindowPlacement(&placement);

	if (!success)
	{
		errors_clear();
		MessageBox("Guerilla ran out of Windows resources to display tag data; try closing some tags.");
	}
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
	CPaintDC dc(this);
	CRect rect(0, 0, 100, 100);
	CBrush brush;

	brush.Attach(reinterpret_cast<HBRUSH>(COLOR_BTNTEXT));
	dc.FillRect(rect, &brush);
}

void tag_view::OnUpdateEditImportTag(CCmdUI* command_ui)
{
	tag_document* doc = GetDocument();

	match_assert(THIS_FILE, 419, doc->IsKindOf(RUNTIME_CLASS(tag_document)));
	command_ui->Enable(tag_has_import_class(doc->m_tag_information.get_group_tag()));
}

void tag_view::OnEditImportTag()
{
	tag_document* doc = GetDocument();

	match_assert(THIS_FILE, 428, doc->IsKindOf(RUNTIME_CLASS(tag_document)));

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
		import_command_exec(command, &error_output);
		import_command_end();

		if (!error_output.m_output.IsEmpty())
		{
			error_dialog dlg(IDD_TOOL_OUTPUT);

			dlg.message = error_output.m_output;
			dlg.DoModal();
		}
	}
}
