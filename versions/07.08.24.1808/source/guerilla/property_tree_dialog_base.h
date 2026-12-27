#ifndef __PROPERTY_TREE_DIALOG_BASE_H__
#define __PROPERTY_TREE_DIALOG_BASE_H__
#pragma once

/* ---------- headers */

#include "guerilla/EasySize.h"
#include "guerilla/PropTree.h"
#include "guerilla/resource.h"

/* ---------- types */

class property_tree_dialog_base : public CDialog
{
public:
	property_tree_dialog_base(long template_id, CWnd* parent = NULL);
	virtual ~property_tree_dialog_base();

	enum
	{
		IDD = IDD_PROPERTY_TREE
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual void initialize_property_tree(CPropTree* property_tree) = 0;

	CPropTree m_property_tree;

private:
	virtual BOOL OnInitDialog();
	afx_msg void OnSize(UINT type, int width, int height);
	afx_msg void OnSizing(UINT side, LPRECT rect);

	DECLARE_EASYSIZE

protected:
	DECLARE_MESSAGE_MAP()
};

#endif // __PROPERTY_TREE_DIALOG_BASE_H__
