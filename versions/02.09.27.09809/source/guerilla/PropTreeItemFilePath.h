#ifndef __PROPTREEITEMFILEPATH_H__
#define __PROPTREEITEMFILEPATH_H__
#pragma once

/* ---------- headers */

#include "guerilla/PropTreeItem.h"
#include "guerilla/file_finder.h"

/* ---------- types */

class CPropTreeItemFilePath : public CPropTreeItem
{
public:
	CPropTreeItemFilePath(BOOL bFindDirectory, bool bHideExtension, CString sRootDirectory, CString sFilter);
	virtual ~CPropTreeItemFilePath();

	virtual CString GetItemText();
	virtual void SetItemText(CString sText);
	virtual void DrawAttribute(CDC* pDC, const RECT& rc);

	virtual void OnMove() {}
	virtual void OnRefresh() {}
	virtual void OnCommit() {}
	virtual void OnActivate();

protected:
	bool m_bHideExtension;
	CString m_sPath;
	file_finder m_finder;
};

#endif // __PROPTREEITEMFILEPATH_H__
