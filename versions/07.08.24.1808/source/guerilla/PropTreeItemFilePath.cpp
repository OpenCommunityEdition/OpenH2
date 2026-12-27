/* ---------- headers */

#include "stdafx.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemFilePath.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\PropTreeItemFilePath.cpp";

/* ---------- code */

CPropTreeItemFilePath::CPropTreeItemFilePath(BOOL bFindDirectory, bool bHideExtension, CString sRootDirectory, CString sFilter) :
	m_bHideExtension(bHideExtension),
	m_finder(bFindDirectory != FALSE, sRootDirectory, sFilter)
{
}

CPropTreeItemFilePath::~CPropTreeItemFilePath()
{
}

CString CPropTreeItemFilePath::GetItemText()
{
	return m_sPath;
}

void CPropTreeItemFilePath::SetItemText(CString sText)
{
	m_sPath = sText;
	return;
}

void CPropTreeItemFilePath::DrawAttribute(CDC* pDC, const RECT& rc)
{
	match_afx_assert(THIS_FILE, 73, m_pProp!=NULL);

	pDC->SelectObject(IsReadOnly() ? m_pProp->GetNormalFont() : m_pProp->GetBoldFont());
	pDC->SetTextColor(RGB(0, 0, 0));
	pDC->SetBkMode(TRANSPARENT);

	CRect r = rc;
	CString item_text = m_sPath;

	if (m_bHideExtension && item_text.ReverseFind('.') != -1)
	{
		item_text = item_text.Left(item_text.ReverseFind('.'));
	}

	pDC->DrawText(item_text, r, DT_SINGLELINE | DT_VCENTER);
}

void CPropTreeItemFilePath::OnActivate()
{
	m_finder.set_relative_path(m_sPath);

	if (m_finder.find())
	{
		m_sPath = m_finder.get_path();
		m_pProp->Invalidate();
	}
}
