/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_frame.h"
#include "guerilla/tag_document.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"

/* ---------- constants */

enum
{
	MAXIMUM_BLOCK_STATES = 256
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(tag_frame, CMDIChildWnd)
	ON_WM_SETFOCUS()
END_MESSAGE_MAP()

/* ---------- code */

IMPLEMENT_DYNCREATE(tag_frame, base_guerilla_child_frame)

tag_frame::tag_frame() :
	m_split(false)
{
}

tag_frame::~tag_frame()
{
}

BOOL tag_frame::OnCreateClient(LPCREATESTRUCT create_struct, CCreateContext* context)
{
	return base_guerilla_child_frame::OnCreateClient(create_struct, context);
}

void tag_frame::OnSetFocus(CWnd* old_window)
{
	base_guerilla_child_frame::OnSetFocus(old_window);

	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (document)
	{
		document->synchronize_block_states(FALSE);
	}
}

void tag_frame::save_preferences(structured_resource_node& node)
{
	tag_document* document = dynamic_cast<tag_document*>(GetActiveDocument());

	if (document)
	{
		tag_information* tag_info = &document->m_tag_information;
		CScrollView* view = m_split ? (CScrollView*)m_splitter.GetPane(1, 0) : (CScrollView*)GetActiveView();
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
			CScrollView* view = m_split ? (CScrollView*)m_splitter.GetPane(1, 0) : (CScrollView*)GetActiveView();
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
