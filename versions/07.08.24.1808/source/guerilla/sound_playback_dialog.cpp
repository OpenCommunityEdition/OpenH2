/* ---------- headers */

#include "stdafx.h"
#include "guerilla/sound_playback_dialog.h"
#include "guerilla/tag_information.h"
#include "sound/sound_remote.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#undef THIS_FILE
static char THIS_FILE[] = ".\\sound_playback_dialog.cpp";

enum
{
	SOUND_SCALE_SLIDER_MAXIMUM = 1000,
	MINIMUM_SOUND_SCALE_UPDATE_MILLISECONDS = 7
};

/* ---------- message map */

#define new match_debug_new(22)
IMPLEMENT_DYNCREATE(sound_playback_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(sound_playback_dialog, field_dialog)
	ON_WM_HSCROLL()
	ON_BN_CLICKED(IDC_SOUND_PLAY, OnPlay)
	ON_BN_CLICKED(IDC_SOUND_STOP, OnStop)
	ON_BN_CLICKED(IDC_SOUND_ALT_TRACK, OnAltTrack)
END_MESSAGE_MAP()

/* ---------- code */

/* 2007 still fills in the commands for the Xbox, but does not send them any more */

sound_playback_dialog::sound_playback_dialog()
{
	m_last_update_time = GetTickCount();
	m_playing = false;
}

sound_playback_dialog::~sound_playback_dialog()
{
	if (m_playing)
	{
		s_stop_sound_command sound_command = { { field_info->tag_info->get_group_tag(), "" }, true };

		csstrnzcpy(sound_command.header.tag_name, field_info->tag_info->get_name(), sizeof(sound_command.header.tag_name));
	}
}

void sound_playback_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_SOUND_SCALE_SLIDER, m_scale_slider);
	DDX_Slider(data_exchange, IDC_SOUND_SCALE_SLIDER, m_scale);

	BOOL save_and_validate = data_exchange->m_bSaveAndValidate;
	data_exchange->m_bSaveAndValidate = FALSE;

	float scale_value = m_scale / 1000.0;
	DDX_Text(data_exchange, IDC_SOUND_SCALE_TEXT, scale_value);

	data_exchange->m_bSaveAndValidate = save_and_validate;

	DDX_Control(data_exchange, IDC_SOUND_PLAY, m_play_button);
	DDX_Control(data_exchange, IDC_SOUND_STOP, m_stop_button);
	DDX_Control(data_exchange, IDC_SOUND_ALT_TRACK, m_alt_track_button);
}

void sound_playback_dialog::OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar)
{
	if (scroll_bar->GetDlgCtrlID() == IDC_SOUND_SCALE_SLIDER)
	{
		UpdateData(TRUE);

		if (m_playing && GetTickCount() - m_last_update_time > MINIMUM_SOUND_SCALE_UPDATE_MILLISECONDS)
		{
			s_set_scale_sound_command sound_command = { { field_info->tag_info->get_group_tag(), "" }, m_scale / 1000.0 };

			csstrnzcpy(sound_command.header.tag_name, field_info->tag_info->get_name(), sizeof(sound_command.header.tag_name));
		}
	}
	else
	{
		field_dialog::OnHScroll(code, position, scroll_bar);
	}
}

int sound_playback_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = field_dialog::create(parent, IDD, field_info, _field_custom);

	if (result)
	{
		UpdateData(FALSE);
		m_scale_slider.SetRange(0, SOUND_SCALE_SLIDER_MAXIMUM);
		m_scale = SOUND_SCALE_SLIDER_MAXIMUM;
		UpdateData(FALSE);

		if (field_info->tag_info->get_group_tag() != LOOPING_SOUND_DEFINITION_TAG)
		{
			m_alt_track_button.ShowWindow(SW_HIDE);
		}
	}

	return result;
}

void sound_playback_dialog::OnPlay()
{
}

void sound_playback_dialog::OnStop()
{
	if (m_playing)
	{
		s_stop_sound_command sound_command = { { field_info->tag_info->get_group_tag(), "" }, false };

		csstrnzcpy(sound_command.header.tag_name, field_info->tag_info->get_name(), sizeof(sound_command.header.tag_name));
		reset_alt_track_button();
	}
}

void sound_playback_dialog::OnAltTrack()
{
	bool success = false;

	if (m_playing)
	{
		s_set_alternate_sound_command sound_command = { { field_info->tag_info->get_group_tag(), "" }, m_alt_track_button.GetCheck() == BST_CHECKED };

		csstrnzcpy(sound_command.header.tag_name, field_info->tag_info->get_name(), sizeof(sound_command.header.tag_name));
	}
}

/* the name is a guess */
void sound_playback_dialog::reset_alt_track_button()
{
	if (m_alt_track_button.GetSafeHwnd())
	{
		m_alt_track_button.SetCheck(BST_UNCHECKED);
	}
}
