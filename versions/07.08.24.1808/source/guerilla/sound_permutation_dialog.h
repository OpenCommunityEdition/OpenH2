#ifndef __SOUND_PERMUTATION_DIALOG_H__
#define __SOUND_PERMUTATION_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/field_dialog.h"
#include "guerilla/resource.h"
#include "guerilla/wave_out_player.h"

/* ---------- types */

/* Shows the length and the name of a permutation of a sound and plays it. */
class c_sound_permutation_dialog : public field_dialog
{
	DECLARE_DYNCREATE(c_sound_permutation_dialog)

public:
	c_sound_permutation_dialog();

	enum
	{
		IDD = IDD_SOUND_PERMUTATION
	};

	virtual int create(CWnd* parent, field_information* field_info);
	virtual bool reset_field_info(field_information* new_field_info);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();

	afx_msg void OnPlay();
	afx_msg void OnStop();
	afx_msg void OnSelchangeLanguage();

	DECLARE_MESSAGE_MAP()

private:
	s_sound_permutation_raw_info* get_raw_info();
	void update_permutation();

	c_wave_out_player m_player;
	CEdit m_length;
	CEdit m_name;
	CComboBox m_language;
};

#endif // __SOUND_PERMUTATION_DIALOG_H__
