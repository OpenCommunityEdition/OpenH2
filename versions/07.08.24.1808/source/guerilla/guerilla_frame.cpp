/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "tag_files/tag_groups.h"
#include "guerilla/guerilla_frame.h"
#include "guerilla/base_guerilla_child_frame.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/resource.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "main/main.h"
#include "shell/shell.h"

#include <shlwapi.h>

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\guerilla_frame.cpp";

#define SOURCE_FILE ".\\guerilla_frame.cpp"

/* ---------- message map */

IMPLEMENT_DYNAMIC(guerilla_frame, CMDIFrameWnd)

/* ---------- code */

guerilla_frame::guerilla_frame()
{
}

guerilla_frame::~guerilla_frame()
{
}

BEGIN_MESSAGE_MAP(guerilla_frame, CMDIFrameWnd)
	ON_WM_CLOSE()
	ON_COMMAND(ID_FILE_EXPORT_ALL, OnFileExportAll)
	ON_WM_CREATE()
	ON_COMMAND(ID_FOCUS_EXPLORER, OnFocusExplorer)
	ON_COMMAND(ID_VIEW_EXPLORER_BAR, OnViewExplorerBar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_EXPLORER_BAR, OnUpdateViewExplorerBar)
END_MESSAGE_MAP()

BOOL guerilla_frame::PreCreateWindow(CREATESTRUCT& create_structure)
{
	BOOL result = FALSE;

	if (CMDIFrameWnd::PreCreateWindow(create_structure))
	{
		create_structure.style &= ~FWS_ADDTOTITLE;
		result = TRUE;
	}

	return result;
}

void guerilla_frame::OnClose()
{
	guerilla.save_current_workspace();
	CMDIFrameWnd::OnClose();
}

// nothing calls these two; their names are ours
void save_window_placement(CArchive& archive, WINDOWPLACEMENT const& placement)
{
	archive << placement.length;
	archive << placement.flags;
	archive << placement.showCmd;
	archive << placement.ptMinPosition;
	archive << placement.ptMaxPosition;
	archive << placement.rcNormalPosition;
}

void load_window_placement(CArchive& archive, WINDOWPLACEMENT& placement)
{
	archive >> placement.length;
	archive >> placement.flags;
	archive >> placement.showCmd;
	archive >> placement.ptMinPosition;
	archive >> placement.ptMaxPosition;
	archive >> placement.rcNormalPosition;
}

void guerilla_frame::save_preferences(structured_resource_node& node)
{
	try
	{
		structured_resource_node& main_frame = node[L"MAINFRAME"];
		WINDOWPLACEMENT base_placement;

		GetWindowPlacement(&base_placement);
		main_frame[L"WINDOWPLACEMENT"] << base_placement;

		WINDOWPLACEMENT window_placement;
		CMDIChildWnd* first_child = MDIGetActive();
		CMDIChildWnd* child = NULL;

		MDINext();
		while (child != first_child)
		{
			child = MDIGetActive();
			match_afx_assert(THIS_FILE, 127, child);
			if (child->IsKindOf(RUNTIME_CLASS(base_guerilla_child_frame)))
			{
				base_guerilla_child_frame* child_frame = static_cast<base_guerilla_child_frame*>(child);
				structured_resource_node::iterator tagframe_prefs = main_frame.add_child(L"TAG_FRAME");

				child_frame->GetWindowPlacement(&window_placement);
				(*tagframe_prefs)[L"WINDOWPLACEMENT"] << window_placement;

				CDocument* document = child->GetActiveDocument();
				CDocTemplate* document_template = document->GetDocTemplate();
				CString doc_type_id;

				document_template->GetDocString(doc_type_id, CDocTemplate::regFileTypeId);
				(*tagframe_prefs)[L"DOC_TYPE_ID"] << doc_type_id;
				(*tagframe_prefs)[L"PATH"] << child->GetActiveDocument()->GetPathName();
				child_frame->save_preferences((*tagframe_prefs)[L"FRAME_DATA"]);
			}
			MDINext();
		}
	}
	catch (std::exception const&)
	{
		error(_error_silent, c_string_resource(80).c_str());
	}
}

void guerilla_frame::load_preferences(structured_resource_node const& node)
{
	try
	{
		structured_resource_node const& main_frame = node[L"MAINFRAME"];

		try
		{
			WINDOWPLACEMENT base_placement;

			main_frame[L"WINDOWPLACEMENT"] >> base_placement;
			SetWindowPlacement(&base_placement);
		}
		catch (std::exception const&)
		{
		}

		CRect base_rect;

		GetWindowRect(base_rect);
		guerilla_application& application = guerilla;

		for (structured_resource_node::const_iterator child_frame_prefs = main_frame.get_first_child(L"TAG_FRAME"); child_frame_prefs; ++child_frame_prefs)
		{
			try
			{
				WINDOWPLACEMENT window_placement;
				CString path;
				CString doc_type_id;

				(*child_frame_prefs)[L"WINDOWPLACEMENT"] >> window_placement;
				(*child_frame_prefs)[L"DOC_TYPE_ID"] >> doc_type_id;
				(*child_frame_prefs)[L"PATH"] >> path;

				CDocTemplate* document_template = application.FindDocTemplate(doc_type_id);

				if (document_template && PathFileExists(path))
				{
					CDocument* document = document_template->OpenDocumentFile(path);

					if (document)
					{
						POSITION first_view = document->GetFirstViewPosition();
						CView* view = document->GetNextView(first_view);
						CFrameWnd* frame = view->GetParentFrame();

						match_assert(SOURCE_FILE, 211, frame!=NULL);
						match_assert(SOURCE_FILE, 212, frame->IsKindOf(RUNTIME_CLASS(base_guerilla_child_frame)));

						CRect window_rect(window_placement.rcNormalPosition);

						frame->GetParent()->ClientToScreen(window_rect);
						if (window_rect.left <= base_rect.right &&
							window_rect.top <= base_rect.bottom &&
							window_rect.right >= base_rect.left &&
							window_rect.bottom >= base_rect.top)
						{
							frame->SetWindowPlacement(&window_placement);
						}

						base_guerilla_child_frame* child_frame = static_cast<base_guerilla_child_frame*>(frame);

						match_assert(SOURCE_FILE, 225, child_frame!=NULL);
						child_frame->load_preferences((*child_frame_prefs)[L"FRAME_DATA"]);
					}
				}
			}
			catch (std::exception const&)
			{
			}
		}
	}
	catch (std::exception const&)
	{
	}
}

// closes the documents of all windows, the name is ours
BOOL guerilla_frame::close_all_documents()
{
	CMDIChildWnd* child = MDIGetActive();
	unsigned char result = TRUE;

	while (child && result)
	{
		CMDIChildWnd* child_frame = child;
		CDocument* document = child_frame->GetActiveDocument();

		result |= document->SaveModified();

		if (result)
		{
			document->OnCloseDocument();
		}

		MDINext();
		child = MDIGetActive();
	}

	return result;
}

void guerilla_frame::OnFileExportAll()
{
	static_cast<guerilla_application*>(AfxGetApp())->OnFileExportAll();
}

BOOL guerilla_frame::Create(LPCTSTR class_name, LPCTSTR window_name, DWORD style, RECT const& rectangle, CWnd* parent, UINT id, CCreateContext* context)
{
	BOOL result = CWnd::Create(class_name, window_name, style, rectangle, parent, id, context);

	return result;
}

int guerilla_frame::OnCreate(LPCREATESTRUCT create_structure)
{
	if (CMDIFrameWnd::OnCreate(create_structure) == -1)
	{
		return -1;
	}

	EnableDocking(CBRS_ALIGN_ANY);

	BOOL result = m_explorer_dialog_bar.Create(this, &m_explorer, _T("Explorer Bar"), explorer_tree_bar::IDD, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | CBRS_LEFT);

	if (result)
	{
		m_explorer_dialog_bar.SetBarStyle(m_explorer_dialog_bar.GetBarStyle() | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC);
		m_explorer_dialog_bar.EnableDocking(CBRS_ALIGN_ANY);
		DockControlBar(&m_explorer_dialog_bar);
	}

	SetWindowText(c_string_resource(52).c_str());

	return 0;
}

BOOL guerilla_frame::update_idle()
{
	return m_explorer.update_idle();
}

void guerilla_frame::OnFocusExplorer()
{
	ShowControlBar(&m_explorer_dialog_bar, TRUE, FALSE);
	m_explorer.SetFocus();
}

void guerilla_frame::OnViewExplorerBar()
{
	ShowControlBar(&m_explorer_dialog_bar, !m_explorer_dialog_bar.IsVisible(), FALSE);
}

void guerilla_frame::OnUpdateViewExplorerBar(CCmdUI* command_ui)
{
	command_ui->SetCheck(m_explorer_dialog_bar.IsVisible());
}

void guerilla_frame::refresh_entire_tree()
{
	m_explorer.refresh_entire_tree();
}

int guerilla_application::Run()
{
	return CWinApp::Run();
}

// empty and without a caller: the name is a guess
void shell_flush(void)
{
}

void shell_idle(void)
{
	MSG message;
	bool quit = false;

	while (shell_application_is_paused() || PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE))
	{
		if (!guerilla.PumpMessage())
		{
			main_exit_game();
			quit = true;
			break;
		}
	}

	if (!quit)
	{
		long idle_count = 0;

		while (!PeekMessage(&message, NULL, 0, 0, PM_NOREMOVE))
		{
			if (!guerilla.OnIdle(idle_count++))
			{
				break;
			}
		}
	}
}

// guerilla does nothing while the game loads; main_slow_loading_callback calls it
void shell_idle_while_loading(void)
{
}
