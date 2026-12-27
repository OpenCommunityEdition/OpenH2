#ifndef __TOOL_INTERFACE_DIALOG_H__
#define __TOOL_INTERFACE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/property_tree_dialog_base.h"

/* ---------- forward declarations */

class CPropTree;
class CPropTreeOptionCombo;

/* ---------- types */

class tool_interface_dialog : public property_tree_dialog_base
{
public:
	tool_interface_dialog(CWnd* parent = NULL);
	virtual ~tool_interface_dialog();

protected:
	virtual void OnOK();
	virtual void initialize_property_tree(CPropTree* property_tree);

	DECLARE_MESSAGE_MAP()

private:
	class CPropTreeCheckItem;

	CPropTreeOptionCombo* command_combo;
};

#endif // __TOOL_INTERFACE_DIALOG_H__
