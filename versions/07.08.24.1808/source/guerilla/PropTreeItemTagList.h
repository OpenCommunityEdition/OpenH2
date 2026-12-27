#ifndef __PROPTREEITEMTAGLIST_H__
#define __PROPTREEITEMTAGLIST_H__
#pragma once

/* ---------- headers */

#include "guerilla/PropTreeItemCombo.h"

/* ---------- types */

// a list of tags to choose from; its last item asks for a tag file
class CPropTreeItemTagList : public CPropTreeItemCombo
{
public:
	CPropTreeItemTagList(unsigned long group_tag);

	virtual void OnCommit();

	virtual bool valid_selection();

protected:
	unsigned long m_group_tag;
};

#endif // __PROPTREEITEMTAGLIST_H__
