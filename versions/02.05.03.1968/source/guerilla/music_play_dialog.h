#ifndef __MUSIC_PLAY_DIALOG_H__
#define __MUSIC_PLAY_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

/* Reconstructed, see music_play_dialog.cpp. */
class music_play_dialog : public field_dialog
{
	DECLARE_DYNCREATE(music_play_dialog)

public:
	music_play_dialog();
	virtual ~music_play_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_MUSIC_PLAY
	};

	CListBox m_track_list;
	CListBox m_play_list;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnAdd();
	afx_msg void OnRemove();
	afx_msg void OnMoveUp();
	afx_msg void OnMoveDown();
	afx_msg void OnPlay();
	afx_msg void OnStop();

	DECLARE_MESSAGE_MAP()

	void fill_track_list();
	void move_selection(int offset);

	CStringArray m_track_names;
	CString m_playing_name;
};

#endif // __MUSIC_PLAY_DIALOG_H__
