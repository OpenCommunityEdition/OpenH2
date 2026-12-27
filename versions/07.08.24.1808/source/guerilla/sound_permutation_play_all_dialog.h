#ifndef __SOUND_PERMUTATION_PLAY_ALL_DIALOG_H__
#define __SOUND_PERMUTATION_PLAY_ALL_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog_named.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/resource.h"
#include "guerilla/wave_out_player.h"

/* ---------- types */

/* "permutation player": a grid that nothing fills in this build */
class c_sound_permutation_play_all_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(c_sound_permutation_play_all_dialog)

public:
	c_sound_permutation_play_all_dialog();

	enum
	{
		IDD = IDD_SOUND_PERMUTATION_PLAY_ALL
	};

	virtual int create(CWnd* parent, field_information* field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	DECLARE_MESSAGE_MAP()

private:
	void play();

	CGridCtrl m_grid;
	c_wave_out_player m_player;
};

#endif // __SOUND_PERMUTATION_PLAY_ALL_DIALOG_H__
