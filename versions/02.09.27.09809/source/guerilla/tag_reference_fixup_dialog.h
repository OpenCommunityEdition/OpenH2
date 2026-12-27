#ifndef __TAG_REFERENCE_FIXUP_DIALOG_H__
#define __TAG_REFERENCE_FIXUP_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/property_tree_dialog_base.h"
#include "guerilla/resource.h"
#include "guerilla/tag_dependencies.h"

#include <deque>

/* ---------- types */

class tag_database;
class CPropTreeItemStatic;
class CPropTreeItemTagList;

class tag_reference_fixup_dialog : public property_tree_dialog_base
{
public:
	tag_reference_fixup_dialog(tag_database* database, CWnd* parent = NULL);
	virtual ~tag_reference_fixup_dialog();

	enum
	{
		IDD = IDD_TAG_REFERENCE_FIXUP
	};

protected:
	virtual void initialize_property_tree(CPropTree* property_tree);
	virtual void OnOK();

	void OnDumpToFile();

	DECLARE_MESSAGE_MAP()

	tag_database* m_database;
	CPropTreeItemStatic* m_root_item;
	std::deque<c_tag_description> m_invalid_references;
	std::deque<CPropTreeItemTagList*> m_items;
};

#endif // __TAG_REFERENCE_FIXUP_DIALOG_H__
