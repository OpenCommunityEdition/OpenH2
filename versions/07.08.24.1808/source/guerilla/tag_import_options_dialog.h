#ifndef __TAG_IMPORT_OPTIONS_DIALOG_H__
#define __TAG_IMPORT_OPTIONS_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/property_tree_dialog_base.h"
#include "guerilla/tag_import_interfaces.h"

/* ---------- types */

class tag_import_options_dialog : public property_tree_dialog_base
{
public:
	tag_import_options_dialog(unsigned long group_tag, const char* name, CWnd* parent = NULL);
	virtual ~tag_import_options_dialog();

protected:
	virtual void initialize_property_tree(CPropTree* property_tree);
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()

	CString m_name;
	unsigned long m_group_tag;
	boost::shared_ptr<importer> m_importer;
};

#endif // __TAG_IMPORT_OPTIONS_DIALOG_H__
