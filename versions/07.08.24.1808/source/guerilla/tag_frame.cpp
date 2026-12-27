/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_document.h"
#include "guerilla/tag_remote_command_view.h"
#include "guerilla/resource.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\tag_frame.cpp";

#define SOURCE_FILE ".\\tag_frame.cpp"

enum
{
	MAXIMUM_BLOCK_STATES = 256
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_frame, CMDIChildWnd)
	ON_UPDATE_COMMAND_UI(ID_VIEW_REMOTE_COMMAND_VIEW, OnUpdateViewRemoteCommandView)
	ON_COMMAND(ID_VIEW_REMOTE_COMMAND_VIEW, OnViewRemoteCommandView)
END_MESSAGE_MAP()

/* ---------- code */

BOOL c_tag_frame_splitter::CreateView(int row, int column, CRuntimeClass* view_class, SIZE size, CCreateContext* context)
{
	BOOL result = FALSE;

	if (!m_remote_view || !m_remote_view->IsKindOf(view_class))
	{
		result = CSplitterWnd::CreateView(row, column, view_class, size, context);

		if (result && view_class->IsDerivedFrom(RUNTIME_CLASS(tag_remote_command_view)))
		{
			match_assert(SOURCE_FILE, 43, m_remote_view==NULL);

			CWnd* remote_view = GetPane(row, column);

			match_assert(SOURCE_FILE, 45, remote_view->IsKindOf(RUNTIME_CLASS(tag_remote_command_view)));

			m_remote_view = remote_view;
		}
	}
	else
	{
		match_assert(SOURCE_FILE, 51, m_remote_view->GetDlgCtrlID()==0);

		m_remote_view->SetDlgCtrlID(IdFromRowCol(row, column));
		m_remote_view->ShowWindow(SW_SHOW);
		result = TRUE;
	}

	return result;
}

void c_tag_frame_splitter::DeleteView(int row, int column)
{
	CWnd* pane = GetPane(row, column);

	if (pane == m_remote_view)
	{
		m_remote_view->SetDlgCtrlID(0);
		m_remote_view->ShowWindow(SW_HIDE);
	}
	else
	{
		CSplitterWnd::DeleteView(row, column);
	}
}

void c_tag_frame_splitter::DeleteRow(int row)
{
	CSplitterWnd::DeleteRow(0);
}

BOOL c_tag_frame_splitter::SplitRow(int position)
{
	BOOL result = CSplitterWnd::SplitRow(position);

	if (result)
	{
		/* the new row, which is the last one, goes to the top */
		for (int column = 0; column < m_nCols; column++)
		{
			CWnd* first_pane = GetPane(0, column);

			first_pane->SetDlgCtrlID(0);
			for (int row = 1; row < m_nRows; row++)
			{
				GetPane(row, column)->SetDlgCtrlID(IdFromRowCol(row - 1, column));
			}
			first_pane->SetDlgCtrlID(IdFromRowCol(m_nRows - 1, column));
		}

		if (m_bHasVScroll)
		{
			for (int row = 1; row < m_nRows; row++)
			{
				CWnd* scroll_bar = GetDlgItem(AFX_IDW_VSCROLL_FIRST + row);

				if (scroll_bar)
				{
					scroll_bar->SetDlgCtrlID(AFX_IDW_VSCROLL_FIRST + row - 1);
				}
			}

			CWnd* scroll_bar = GetDlgItem(AFX_IDW_VSCROLL_FIRST);

			if (scroll_bar)
			{
				scroll_bar->SetDlgCtrlID(AFX_IDW_VSCROLL_FIRST + m_nRows - 1);
			}
		}

		CSize remote_size = ((CScrollView*)m_remote_view)->GetTotalSize();

		SetRowInfo(0, remote_size.cy, 1);
		RecalcLayout();
	}

	return result;
}

#define new match_debug_new(130)
IMPLEMENT_DYNCREATE(tag_frame, base_guerilla_child_frame)
#undef new

tag_frame::tag_frame() :
	m_split(true)
{
}

tag_frame::~tag_frame()
{
}

BOOL tag_frame::OnCreateClient(LPCREATESTRUCT create_struct, CCreateContext* context)
{
	if (m_split)
	{
		if (!m_splitter.Create(this, 2, 1, CSize(1, 1), context))
		{
			return FALSE;
		}

		m_splitter.m_pDynamicViewClass = RUNTIME_CLASS(tag_remote_command_view);

		return TRUE;
	}
	else
	{
		return base_guerilla_child_frame::OnCreateClient(create_struct, context);
	}
}

/* own name: the view with the fields of the tag */
CScrollView* tag_frame::get_scroll_view()
{
	CWnd* view;

	if (m_split)
	{
		view = m_splitter.GetPane(m_splitter.GetRowCount() - 1, 0);
	}
	else
	{
		view = GetActiveView();
	}

	return (CScrollView*)view;
}

void tag_frame::save_preferences(structured_resource_node& node)
{
	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (document)
	{
		tag_information* tag_info = &document->m_tag_information;
		long block_states[MAXIMUM_BLOCK_STATES];

		node[L"SCROLL_POSITION"] << get_scroll_view()->GetScrollPosition();

		short block_state_count = tag_info->get_first_field()->save_block_states(block_states, MAXIMUM_BLOCK_STATES);
		short state_index;
		structured_resource_node::iterator block_state_node = node.add_child(L"BLOCK_STATES");

		(*block_state_node)[L"BLOCK_STATE_COUNT"] << block_state_count;
		for (state_index = 0; state_index < block_state_count; state_index++)
		{
			*block_state_node->add_child(L"BLOCK_STATE") << block_states[state_index];
		}
	}
}

void tag_frame::load_preferences(const structured_resource_node& node)
{
	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (document)
	{
		try
		{
			CScrollView* view = get_scroll_view();
			CPoint scroll_position;

			node[L"SCROLL_POSITION"] >> scroll_position;
			view->ScrollToPosition(scroll_position);
		}
		catch (...)
		{
		}

		try
		{
			short block_state_count;
			long block_states[MAXIMUM_BLOCK_STATES] = { 0 };
			short state_index;
			const structured_resource_node& states = node[L"BLOCK_STATES"];

			states[L"BLOCK_STATE_COUNT"] >> block_state_count;

			structured_resource_node::const_iterator block_state_value = states.get_first_child(L"BLOCK_STATE");

			for (state_index = 0; block_state_value && state_index < block_state_count; ++block_state_value, state_index++)
			{
				*block_state_value >> block_states[state_index];
			}
			document->m_tag_information.get_first_field()->restore_block_states(block_states, block_state_count);
			document->synchronize_block_states(FALSE);
		}
		catch (...)
		{
		}
	}
}

void tag_frame::OnUpdateViewRemoteCommandView(CCmdUI* command_ui)
{
	command_ui->Enable(m_split);
	if (m_split)
	{
		CWnd* pane = m_splitter.GetPane(0, 0);

		command_ui->SetCheck(pane->IsWindowVisible());
	}
}

void tag_frame::OnViewRemoteCommandView()
{
	toggle_split();
}

void tag_frame::toggle_split()
{
	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (tag_group_has_remote_commands(document->m_tag_information.get_group_tag()) && m_split)
	{
		if (m_splitter.GetRowCount() > 1)
		{
			m_splitter.DeleteRow(0);
		}
		else
		{
			m_splitter.SplitRow(40);
		}
	}
}
