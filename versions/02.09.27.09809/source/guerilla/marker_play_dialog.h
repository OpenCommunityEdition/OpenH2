#ifndef __MARKER_PLAY_DIALOG_H__
#define __MARKER_PLAY_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/wave_out_player.h"

/* ---------- types */

class c_marker_play_dialog : public field_dialog
{
	DECLARE_DYNCREATE(c_marker_play_dialog)

public:
	enum
	{
		IDD = IDD_MARKER_PLAY
	};

	virtual int create(CWnd* parent, field_information* field_info);
	virtual bool reset_field_info(field_information* field_info);

protected:
	afx_msg void OnPlay();
	afx_msg void OnStop();

	DECLARE_MESSAGE_MAP()

	c_wave_out_player m_player;
};

#endif // __MARKER_PLAY_DIALOG_H__
