/* ---------- headers */

#include "stdafx.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemFilePath.h"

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
}

void CPropTreeItemFilePath::DrawAttribute(CDC* pDC, const RECT& rc)
{
	pDC->SelectObject(IsReadOnly() ? m_pProp->GetNormalFont() : m_pProp->GetBoldFont());
	pDC->SetTextColor(RGB(0, 0, 0));
	pDC->SetBkMode(TRANSPARENT);

	CRect r = rc;
	CString sText = m_sPath;

	if (m_bHideExtension && sText.ReverseFind('.') != -1)
	{
		sText = sText.Left(sText.ReverseFind('.'));
	}

	pDC->DrawText(sText, r, DT_SINGLELINE | DT_VCENTER);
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
