/* ---------- headers */

#include "stdafx.h"
#include "guerilla/marker_play_dialog.h"
#include "guerilla/tag_information.h"
#include "tag_files/tag_groups.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\marker_play_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(11)
IMPLEMENT_DYNCREATE(c_marker_play_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_marker_play_dialog, field_dialog)
	ON_BN_CLICKED(IDC_DATA_PLAY, OnPlay)
	ON_BN_CLICKED(IDC_DATA_STOP, OnStop)
END_MESSAGE_MAP()

/* ---------- code */

int c_marker_play_dialog::create(CWnd* parent, field_information* field_info)
{
	return field_dialog::create(parent, IDD, field_info, _field_custom);
}

bool c_marker_play_dialog::reset_field_info(field_information* field_info)
{
	m_player.stop();

	return field_dialog::reset_field_info(field_info);
}

void c_marker_play_dialog::OnPlay()
{
}

void c_marker_play_dialog::OnStop()
{
	m_player.stop();
}
