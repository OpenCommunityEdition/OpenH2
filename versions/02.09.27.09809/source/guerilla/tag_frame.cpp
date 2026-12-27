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

#undef THIS_FILE
#define THIS_FILE ".\\tag_frame.cpp"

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
	BOOL result;

	if (m_remote_view && m_remote_view->IsKindOf(view_class))
	{
		match_assert(THIS_FILE, 51, m_remote_view->GetDlgCtrlID()==0);

		m_remote_view->SetDlgCtrlID(IdFromRowCol(row, column));
		m_remote_view->ShowWindow(SW_SHOW);
		result = TRUE;
	}
	else
	{
		result = CSplitterWnd::CreateView(row, column, view_class, size, context);

		if (result && view_class->IsDerivedFrom(RUNTIME_CLASS(tag_remote_command_view)))
		{
			match_assert(THIS_FILE, 43, m_remote_view==NULL);

			CWnd* remote_view = GetPane(row, column);

			match_assert(THIS_FILE, 45, remote_view->IsKindOf(RUNTIME_CLASS(tag_remote_command_view)));

			m_remote_view = remote_view;
		}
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
				int id = IdFromRowCol(row - 1, column);

				GetPane(row, column)->SetDlgCtrlID(id);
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

		SetRowInfo(0, ((CScrollView*)m_remote_view)->GetTotalSize().cy, 1);
		RecalcLayout();
	}

	return result;
}

IMPLEMENT_DYNCREATE(tag_frame, base_guerilla_child_frame)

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

		m_splitter.set_dynamic_view_class(RUNTIME_CLASS(tag_remote_command_view));

		return TRUE;
	}

	return base_guerilla_child_frame::OnCreateClient(create_struct, context);
}

void tag_frame::OnUpdateViewRemoteCommandView(CCmdUI* command_ui)
{
	command_ui->Enable(m_split);
	if (m_split)
	{
		command_ui->SetCheck(m_splitter.GetPane(0, 0)->IsWindowVisible());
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

void tag_frame::save_preferences(structured_resource_node& node)
{
	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (document)
	{
		tag_information* tag_info = &document->m_tag_information;
		CScrollView* view = m_split ? (CScrollView*)m_splitter.GetPane(m_splitter.GetRowCount() - 1, 0) : (CScrollView*)GetActiveView();
		long block_states[MAXIMUM_BLOCK_STATES];

		node["SCROLL_POSITION"] << view->GetScrollPosition();

		short block_state_count = tag_info->get_first_field()->save_block_states(block_states, MAXIMUM_BLOCK_STATES);
		structured_resource_node::iterator block_state_node = node.add_child("BLOCK_STATES");

		(*block_state_node)["BLOCK_STATE_COUNT"] << block_state_count;
		for (short state_index = 0; state_index < block_state_count; state_index++)
		{
			*(*block_state_node).add_child("BLOCK_STATE") << block_states[state_index];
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
			CScrollView* view = m_split ? (CScrollView*)m_splitter.GetPane(m_splitter.GetRowCount() - 1, 0) : (CScrollView*)GetActiveView();
			POINT scroll_position;

			node["SCROLL_POSITION"] >> scroll_position;
			view->ScrollToPosition(scroll_position);
		}
		catch (...)
		{
		}

		try
		{
			long block_states[MAXIMUM_BLOCK_STATES] = { 0 };
			const structured_resource_node& states = node["BLOCK_STATES"];
			short block_state_count;

			states["BLOCK_STATE_COUNT"] >> block_state_count;

			structured_resource_node::const_iterator block_state_value = states.get_first_child("BLOCK_STATE");

			for (short state_index = 0; block_state_value && state_index < block_state_count; ++block_state_value, state_index++)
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
