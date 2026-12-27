/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/multi_tag_document.h"
#include "guerilla/multi_tag_frame.h"
#include "guerilla/structured_resource.h"
#include "guerilla/tag_block_path.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define GRID_CONTROL_NODE_NAME L"GRID_CONTROL"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\multi_tag_frame.cpp";

/* ---------- message map */

#define new match_debug_new(34)
IMPLEMENT_DYNCREATE(multi_tag_frame, base_guerilla_child_frame)
#undef new

BEGIN_MESSAGE_MAP(multi_tag_frame, base_guerilla_child_frame)
	ON_WM_ERASEBKGND()
	ON_COMMAND(ID_EDIT_PASTE, OnEditPaste)
	ON_COMMAND(ID_EDIT_COPY, OnEditCopy)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

#define new match_debug_new(24)
IMPLEMENT_DYNCREATE(CIHATEMFCGridView, CView)
#undef new

BEGIN_MESSAGE_MAP(CIHATEMFCGridView, CView)
	ON_WM_SETFOCUS()
	ON_WM_SIZE()
	ON_WM_CREATE()
END_MESSAGE_MAP()

/* ---------- code */

void CIHATEMFCGridView::OnDraw(CDC* dc)
{
}

multi_tag_frame::multi_tag_frame() :
	active_grid(NULL)
{
}

multi_tag_frame::~multi_tag_frame()
{
}

BOOL multi_tag_frame::OnCreateClient(LPCREATESTRUCT create_struct, CCreateContext* context)
{
	base_guerilla_child_frame::OnCreateClient(create_struct, context);

	multi_tag_document* document = static_cast<multi_tag_document*>(context->m_pCurrentDoc);

	document->set_parent_frame(this);

	return TRUE;
}

void multi_tag_frame::initialize_everything()
{
	{
		HMONITOR monitor;
		MONITORINFO mi;
		CRect window_rect;
		CRect monitor_rect;

		GetWindowRect(&window_rect);
		monitor = MonitorFromRect(&window_rect, MONITOR_DEFAULTTONEAREST);
		mi.cbSize = sizeof(mi);
		GetMonitorInfo(monitor, &mi);
		monitor_rect = mi.rcWork;

		CRect final_rect;

		final_rect.IntersectRect(&window_rect, &monitor_rect);
		CWnd::FromHandle(GetMDIFrame()->m_hWndMDIClient)->ScreenToClient(&final_rect);

		if (final_rect.Width() > 100 && final_rect.Height() > 50)
		{
			SetWindowPos(NULL, final_rect.left, final_rect.top, final_rect.Width(), final_rect.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
		}
	}

	CIHATEMFCGridView* view = static_cast<CIHATEMFCGridView*>(GetDescendantWindow(AFX_IDW_PANE_FIRST, TRUE));
	multi_tag_document* document = static_cast<multi_tag_document*>(GetActiveDocument());

	{
		CRect client_rect;

		view->GetClientRect(client_rect);

		s_tag_grid_definition grid_definition = { document->group_tag, NONE };

		tag_grid.reset(create_tag_edit_grid(this, client_rect, view, 0, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL, 0, &grid_definition));
	}

	active_grid = dynamic_cast<edit_grid*>(tag_grid.get());
	view->set_active_grid(active_grid);

	if (active_grid)
	{
		GetActiveDocument()->SetTitle(active_grid->get_title());
	}
	else
	{
		PostMessage(WM_CLOSE);
	}
}

void multi_tag_frame::open_block(boost::shared_ptr<tag_block_path> path, bool new_window)
{
	if (!new_window)
	{
		CIHATEMFCGridView* view = static_cast<CIHATEMFCGridView*>(GetDescendantWindow(AFX_IDW_PANE_FIRST, TRUE));
		unsigned long group_tag = static_cast<multi_tag_document*>(GetActiveDocument())->group_tag;
		CRect client_rect;

		view->GetClientRect(client_rect);

		boost::shared_ptr<edit_grid> new_edit_grid(create_block_edit_grid(this, client_rect, view, 0, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL, 0, path));

		block_grids.push(new_edit_grid);
		view->set_active_grid(new_edit_grid.get());
		new_edit_grid->set_focus();
		active_grid = new_edit_grid.get();
		GetActiveDocument()->SetTitle(new_edit_grid->get_title());
	}
	else
	{
		long tag_index = path->get_tag_index();
		const char* tag_name = tag_get_name(tag_index);
		CString full_path = path_from_name_and_group(tag_name, tag_group_get(tag_get_group_tag(tag_index)));
		multi_tag_document* document = dynamic_cast<multi_tag_document*>(guerilla.OpenDocumentFile(full_path + _T(".multi_tag")));

		if (document)
		{
			document->open_tag(c_string_converter(full_path).get_wide());
			document->parent_frame->open_block(path, false);
		}
	}
}

bool multi_tag_frame::on_x_button_down(long button)
{
	CIHATEMFCGridView* view = static_cast<CIHATEMFCGridView*>(GetDescendantWindow(AFX_IDW_PANE_FIRST, TRUE));

	view->set_active_grid(NULL);

	if (!block_grids.empty())
	{
		boost::shared_ptr<edit_grid> last_active_grid_ctrl = block_grids.top();

		block_grids.pop();

		if (!block_grids.empty())
		{
			active_grid = block_grids.top().get();
		}
		else
		{
			boost::shared_ptr<tag_block_path> parent_path = active_grid->get_parent_path();

			if (parent_path.get())
			{
				open_block(parent_path, false);

				return true;
			}
			else
			{
				active_grid = dynamic_cast<edit_grid*>(tag_grid.get());
			}
		}
	}

	view->set_active_grid(active_grid);
	active_grid->set_focus();
	GetActiveDocument()->SetTitle(active_grid->get_title());

	return true;
}

void multi_tag_frame::refresh()
{
	if (active_grid)
	{
		GetActiveDocument()->SetTitle(active_grid->get_title());
	}
}

void multi_tag_frame::set_document_name(const wchar_t* name)
{
	GetActiveDocument()->SetPathName(CString(name) + _T(".multi_tag"), TRUE);
}

void multi_tag_frame::close()
{
	GetActiveDocument()->OnCloseDocument();
}

void multi_tag_frame::open_tag(const wchar_t* name)
{
	tag_grid->open_tag(name);
	GetActiveDocument()->SetTitle(active_grid->get_title());
}

void multi_tag_frame::save_modified_tags()
{
	tag_grid->try_save_modified_tags();
}

bool multi_tag_frame::try_to_close()
{
	return !tag_grid || tag_grid->try_to_close();
}

void multi_tag_frame::save_preferences(structured_resource_node& node)
{
	if (tag_grid.get())
	{
		tag_grid->save_preferences(node[GRID_CONTROL_NODE_NAME]);
	}
}

void multi_tag_frame::load_preferences(const structured_resource_node& node)
{
	if (tag_grid.get())
	{
		tag_grid->load_preferences(node[GRID_CONTROL_NODE_NAME]);
	}
}

BOOL multi_tag_frame::OnEraseBkgnd(CDC* dc)
{
	return TRUE;
}

void multi_tag_frame::OnEditPaste()
{
	active_grid->paste_from_clipboard();
}

void multi_tag_frame::OnEditCopy()
{
	active_grid->copy_to_clipboard();
}
