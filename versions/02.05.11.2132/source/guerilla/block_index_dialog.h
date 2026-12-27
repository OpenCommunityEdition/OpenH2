#ifndef __BLOCK_INDEX_DIALOG_H__
#define __BLOCK_INDEX_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCComboBox.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"

/* ---------- types */

class block_index_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(block_index_dialog)

public:
	block_index_dialog();

	virtual int create(CWnd* parent, field_information* field_info);

	enum
	{
		IDD = IDD_BLOCK_INDEX
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	afx_msg void OnBlockIndexDropdown();
	afx_msg void OnBlockIndexSelectionOK();
	afx_msg void OnDrawItem(int control_id, LPDRAWITEMSTRUCT draw_item);
	afx_msg void OnSelchangeBlockIndex();
	afx_msg void OnMeasureItem(int control_id, LPMEASUREITEMSTRUCT measure_item);

	DECLARE_MESSAGE_MAP()

	FieldCComboBox m_block_index;
};

#endif // __BLOCK_INDEX_DIALOG_H__
