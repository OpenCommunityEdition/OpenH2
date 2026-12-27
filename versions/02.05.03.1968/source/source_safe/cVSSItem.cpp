/* ---------- headers */

#include "cseries/cseries_platform.h"
#include "source_safe/ssauto.h"

#include "cseries/cseries.h"
#include "source_safe/cVSSItem.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\source_safe\\cVSSItem.cpp"

enum
{
	MAXIMUM_ERROR_LENGTH = 256
};

/* ---------- code */

cVSSItem::cVSSItem(IVSSItem *pItem)
{
	match_assert(THIS_FILE, 21, pItem);

	m_pItem = pItem;
}

cVSSItem::~cVSSItem()
{
	match_assert(THIS_FILE, 27, m_pItem);

	m_pItem->Release();
}

long cVSSItem::IsCheckedOut(void)
{
	long lStatus;

	match_assert(THIS_FILE, 34, m_pItem);

	m_pItem->get_IsCheckedOut(&lStatus);

	return lStatus;
}

bool cVSSItem::IsDifferent(void)
{
	VARIANT_BOOL bDifferent;

	match_assert(THIS_FILE, 42, m_pItem);

	m_pItem->get_IsDifferent(NULL, &bDifferent);

	return bDifferent != 0;
}

bool cVSSItem::Binary(void)
{
	VARIANT_BOOL bBinary;

	match_assert(THIS_FILE, 50, m_pItem);

	m_pItem->get_Binary(&bBinary);

	return bBinary != 0;
}

long cVSSItem::VersionNumber(void)
{
	long lVersion;

	match_assert(THIS_FILE, 58, m_pItem);

	m_pItem->get_VersionNumber(&lVersion);

	return lVersion;
}

bool cVSSItem::IsFile(void)
{
	int iType;

	match_assert(THIS_FILE, 65, m_pItem);

	m_pItem->get_Type(&iType);

	return iType == VSSITEM_FILE;
}

void cVSSItem::Name(char **ppchName)
{
	BSTR bStr;
	char *lStr;

	match_assert(THIS_FILE, 76, m_pItem);

	m_pItem->get_Name(&bStr);
	BSTRToNewLPTSTR(bStr, &lStr);
	match_assert(THIS_FILE, 79, lStr);

	*ppchName = lStr;
	SysFreeString(bStr);
}

void cVSSItem::LocalPath(char **ppchPath)
{
	BSTR bStr;
	char *lStr;

	match_assert(THIS_FILE, 89, m_pItem);

	m_pItem->get_LocalSpec(&bStr);
	BSTRToNewLPTSTR(bStr, &lStr);
	match_assert(THIS_FILE, 92, lStr);

	*ppchPath = lStr;
	SysFreeString(bStr);
}

void cVSSItem::SSPath(char **ppchPath)
{
	BSTR bStr;
	char *lStr;

	match_assert(THIS_FILE, 102, m_pItem);

	m_pItem->get_Spec(&bStr);
	BSTRToNewLPTSTR(bStr, &lStr);
	match_assert(THIS_FILE, 105, lStr);

	*ppchPath = lStr;
	SysFreeString(bStr);
}

char *cVSSItem::Checkout(bool bExclusive, char const *pchComment)
{
	char *pchError = NULL;
	char *pchPath;
	BSTR bComment = NULL;
	long iFlags = (bExclusive ? VSSFLAG_CHKEXCLUSIVEYES : VSSFLAG_CHKEXCLUSIVENO) | VSSFLAG_GETYES;

	if (pchComment)
	{
		match_assert(THIS_FILE, 120, m_pItem);

		LPCTSTRToNewBSTR(&bComment, pchComment);
	}

	LocalPath(&pchPath);

	if (pchPath)
	{
		BSTR bPath;

		match_assert(THIS_FILE, 129, m_pItem);

		LPCTSTRToNewBSTR(&bPath, pchPath);

		if (m_pItem->Checkout(bComment, bPath, iFlags) != S_OK)
		{
			pchError = new char[MAXIMUM_ERROR_LENGTH];
			sprintf(pchError, "ERROR: checking out file %s", pchPath);
		}

		if (bPath)
		{
			SysFreeString(bPath);
		}

		delete[] pchPath;
	}
	else
	{
		pchError = new char[MAXIMUM_ERROR_LENGTH];
		sprintf(pchError, "ERROR: could not generate local path name");
	}

	if (bComment)
	{
		SysFreeString(bComment);
	}

	return pchError;
}

char *cVSSItem::Checkin(char const *pchComment)
{
	char *pchError = NULL;
	char *pchPath;
	BSTR bComment = NULL;

	if (pchComment)
	{
		match_assert(THIS_FILE, 165, m_pItem);

		LPCTSTRToNewBSTR(&bComment, pchComment);
	}

	LocalPath(&pchPath);

	if (pchPath)
	{
		BSTR bPath = NULL;

		match_assert(THIS_FILE, 174, m_pItem);

		LPCTSTRToNewBSTR(&bPath, pchPath);

		if (m_pItem->Checkin(bComment, bPath, 0) != S_OK)
		{
			pchError = new char[MAXIMUM_ERROR_LENGTH];
			sprintf(pchError, "ERROR: checking in file %s", pchPath);
		}

		if (bPath)
		{
			SysFreeString(bPath);
		}

		delete[] pchPath;
	}
	else
	{
		pchError = new char[MAXIMUM_ERROR_LENGTH];
		sprintf(pchError, "ERROR: could not generate local path name");
	}

	if (bComment)
	{
		SysFreeString(bComment);
	}

	return pchError;
}

char *cVSSItem::UndoCheckout(void)
{
	char *pchError = NULL;
	char *pchPath;

	LocalPath(&pchPath);

	if (pchPath)
	{
		BSTR bPath = NULL;

		match_assert(THIS_FILE, 213, m_pItem);

		LPCTSTRToNewBSTR(&bPath, pchPath);

		if (m_pItem->UndoCheckout(bPath, 0) != S_OK)
		{
			pchError = new char[MAXIMUM_ERROR_LENGTH];
			sprintf(pchError, "ERROR: undoing checkout for file %s", pchPath);
		}

		if (bPath)
		{
			SysFreeString(bPath);
		}

		delete[] pchPath;
	}
	else
	{
		pchError = new char[MAXIMUM_ERROR_LENGTH];
		sprintf(pchError, "ERROR: could not generate local path name");
	}

	return pchError;
}

char *cVSSItem::GetLatest(void)
{
	char *pchError = NULL;
	char *pchPath;

	LocalPath(&pchPath);

	if (pchPath)
	{
		BSTR bPath = NULL;

		match_assert(THIS_FILE, 249, m_pItem);

		LPCTSTRToNewBSTR(&bPath, pchPath);

		if (m_pItem->Get(&bPath, 0) != S_OK)
		{
			pchError = new char[MAXIMUM_ERROR_LENGTH];
			sprintf(pchError, "ERROR: getting latest file for file %s", pchPath);
		}

		if (bPath)
		{
			SysFreeString(bPath);
		}

		delete[] pchPath;
	}
	else
	{
		pchError = new char[MAXIMUM_ERROR_LENGTH];
		sprintf(pchError, "ERROR: could not generate local path name");
	}

	return pchError;
}

unsigned long cVSSItem::GetItemStatus(void)
{
	unsigned long ulStatus = FLAG(_vss_item_exists_bit);
	long lCheckedOut = IsCheckedOut();

	SET_FLAG(ulStatus, _vss_item_checked_out_by_me_bit, lCheckedOut == VSSFILE_CHECKEDOUT_ME);
	SET_FLAG(ulStatus, _vss_item_checked_out_by_other_bit, lCheckedOut == VSSFILE_CHECKEDOUT);
	SET_FLAG(ulStatus, _vss_item_different_bit, IsDifferent());
	SET_FLAG(ulStatus, _vss_item_file_bit, IsFile());
	SET_FLAG(ulStatus, _vss_item_project_bit, !TEST_FLAG(ulStatus, _vss_item_file_bit));
	SET_FLAG(ulStatus, _vss_item_binary_bit, Binary());

	return ulStatus;
}
