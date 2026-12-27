/* ---------- headers */

#include "stdafx.h"
#include "guerilla/sound_permutation_play_all_dialog.h"
#include "guerilla/tag_information.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\sound_permutation_play_all_dialog.cpp";

/* ---------- message map */

#define new match_debug_new(14)
IMPLEMENT_DYNCREATE(c_sound_permutation_play_all_dialog, field_dialog_named)
#undef new

c_sound_permutation_play_all_dialog::c_sound_permutation_play_all_dialog()
{
}

BEGIN_MESSAGE_MAP(c_sound_permutation_play_all_dialog, field_dialog_named)
END_MESSAGE_MAP()

/* ---------- code */

void c_sound_permutation_play_all_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);

	DDX_Control(data_exchange, IDC_SOUND_PERMUTATION_GRID, m_grid);
}

int c_sound_permutation_play_all_dialog::create(CWnd* parent, field_information* field_info)
{
	BOOL result = FALSE;

	if (tag_get_group_tag(field_info->tag_info->tag_index) == SOUND_DEFINITION_TAG)
	{
		if (field_dialog_named::create(parent, IDD, field_info, field_info->field->type))
		{
			result = TRUE;
		}
	}

	return result;
}

// empty and without a caller: the name is a guess
void c_sound_permutation_play_all_dialog::play()
{
}
