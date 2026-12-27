#ifndef __SOUND_PLAYBACK_DIALOG_H__
#define __SOUND_PLAYBACK_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"

/* ---------- types */

class sound_playback_dialog : public field_dialog
{
	DECLARE_DYNCREATE(sound_playback_dialog)

public:
	sound_playback_dialog();
	virtual ~sound_playback_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar);

	enum
	{
		IDD = IDD_SOUND_PLAYBACK
	};

	CSliderCtrl m_scale_slider;
	int m_scale;
	CButton m_play_button;
	CButton m_stop_button;
	CButton m_alt_track_button;

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnPlay();
	afx_msg void OnStop();
	afx_msg void OnAltTrack();
	void reset_alt_track_button();

	DECLARE_MESSAGE_MAP()

	DWORD m_last_update_time;
	bool m_playing;
};

#endif // __SOUND_PLAYBACK_DIALOG_H__
