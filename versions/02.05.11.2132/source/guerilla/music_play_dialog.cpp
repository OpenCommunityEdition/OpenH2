/* Reconstructed. No code of this file is left in guerilla.exe but three inline functions of CListBox (GetItemData, SetItemData and ResetContent): nothing
	used the dialog any more, so the linker dropped it. Known are the name of the file, from the link map, and in all likelihood the layout of the dialog:
	template 6035, which nothing in the program uses, has two lists and the buttons Add, Remove, Move Up, Move Down, Play and Stop. The names and the
	code are a guess, after sound_playback_dialog.cpp. */

/* ---------- headers */

#include "stdafx.h"
#include "guerilla/music_play_dialog.h"
#include "guerilla/guerilla_application.h"
#include "networking/tools/remote_command.h"
#include "sound/sound_remote.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"

/* ---------- message map */

IMPLEMENT_DYNCREATE(music_play_dialog, field_dialog)

BEGIN_MESSAGE_MAP(music_play_dialog, field_dialog)
	ON_BN_CLICKED(IDC_MUSIC_ADD, OnAdd)
	ON_BN_CLICKED(IDC_MUSIC_REMOVE, OnRemove)
	ON_BN_CLICKED(IDC_MUSIC_MOVE_UP, OnMoveUp)
	ON_BN_CLICKED(IDC_MUSIC_MOVE_DOWN, OnMoveDown)
	ON_BN_CLICKED(IDC_MUSIC_PLAY, OnPlay)
	ON_BN_CLICKED(IDC_MUSIC_STOP, OnStop)
END_MESSAGE_MAP()

/* ---------- code */

music_play_dialog::music_play_dialog()
{
}

music_play_dialog::~music_play_dialog()
{
	OnStop();
}

void music_play_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	DDX_Control(data_exchange, IDC_MUSIC_TRACK_LIST, m_track_list);
	DDX_Control(data_exchange, IDC_MUSIC_PLAY_LIST, m_play_list);
}

int music_play_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = field_dialog::create(parent, IDD, field_info, _field_custom);

	UpdateData(FALSE);
	fill_track_list();

	return result;
}

/* The data of an item in both lists is the index of its name in m_track_names. */
void music_play_dialog::fill_track_list()
{
	tag_file_index_iterator iterator;
	tag_file_index_file file;

	m_track_list.ResetContent();
	m_play_list.ResetContent();
	m_track_names.RemoveAll();

	tag_file_index_iterator_new(&iterator, tag_file_index_get(), LOOPING_SOUND_DEFINITION_TAG, NULL, false);

	while (tag_file_index_iterator_next(&iterator, &file))
	{
		m_track_list.SetItemData(m_track_list.AddString(file.short_name), m_track_names.Add(file.name));
	}
}

void music_play_dialog::OnAdd()
{
	int selection = m_track_list.GetCurSel();

	if (selection != LB_ERR)
	{
		CString name;

		m_track_list.GetText(selection, name);
		m_play_list.SetItemData(m_play_list.AddString(name), m_track_list.GetItemData(selection));
	}
}

void music_play_dialog::OnRemove()
{
	int selection = m_play_list.GetCurSel();

	if (selection != LB_ERR)
	{
		m_play_list.DeleteString(selection);
	}
}

void music_play_dialog::move_selection(int offset)
{
	int selection = m_play_list.GetCurSel();
	int new_selection = selection + offset;

	if (selection != LB_ERR && new_selection >= 0 && new_selection < m_play_list.GetCount())
	{
		CString name;
		DWORD track_index = m_play_list.GetItemData(selection);

		m_play_list.GetText(selection, name);
		m_play_list.DeleteString(selection);
		m_play_list.InsertString(new_selection, name);
		m_play_list.SetItemData(new_selection, track_index);
		m_play_list.SetCurSel(new_selection);
	}
}

void music_play_dialog::OnMoveUp()
{
	move_selection(-1);
}

void music_play_dialog::OnMoveDown()
{
	move_selection(1);
}

void music_play_dialog::OnPlay()
{
	int selection = m_play_list.GetCurSel();

	if (selection != LB_ERR && check_xbox_connection())
	{
		s_start_sound_command command = { { LOOPING_SOUND_DEFINITION_TAG, "" }, 1.0f };

		OnStop();
		csstrnzcpy(command.header.tag_name, m_track_names[m_play_list.GetItemData(selection)], sizeof(command.header.tag_name));

		if (send_remote_sound_command(_sound_command_start_sound, &command, sizeof(command)))
		{
			m_playing_name = command.header.tag_name;
		}
	}
}

void music_play_dialog::OnStop()
{
	if (remote_command_connected() && !m_playing_name.IsEmpty())
	{
		s_stop_sound_command command = { { LOOPING_SOUND_DEFINITION_TAG, "" } };

		csstrnzcpy(command.header.tag_name, m_playing_name, sizeof(command.header.tag_name));

		if (send_remote_sound_command(_sound_command_stop_sound, &command, sizeof(command)))
		{
			m_playing_name.Empty();
		}
	}
}
