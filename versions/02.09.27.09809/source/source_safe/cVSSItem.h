#ifndef __CVSSITEM_H__
#define __CVSSITEM_H__
#pragma once

/* ---------- forward declarations */

struct IVSSItem;

/* ---------- constants */

/* cVSSItem::GetItemStatus(); an item that does not exist has none of these */
enum
{
	_vss_item_exists_bit = 0,
	_vss_item_unused_bit,
	_vss_item_checked_out_by_me_bit,
	_vss_item_checked_out_by_other_bit,
	_vss_item_different_bit,
	_vss_item_file_bit,
	_vss_item_project_bit,
	_vss_item_binary_bit
};

/* ---------- classes */

/* A file or project in the SourceSafe database. Comes from cVSS and cVSSProject. */
class cVSSItem
{
	friend class cVSS;
	friend class cVSSProject;

public:
	~cVSSItem();

	long IsCheckedOut(void);
	bool IsDifferent(void);
	bool Binary(void);
	long VersionNumber(void);
	bool IsFile(void);

	/* these return a new string, which the caller deletes */
	void Name(char **ppchName);
	void LocalPath(char **ppchPath);
	void SSPath(char **ppchPath);

	/* these return NULL or an error message, which the caller deletes */
	char *Checkout(bool bExclusive, char const *pchComment);
	char *Checkin(char const *pchComment);
	char *UndoCheckout(void);
	char *GetLatest(void);

	unsigned long GetItemStatus(void);

private:
	cVSSItem(IVSSItem *pItem);

	IVSSItem *m_pItem;
};

/* ---------- prototypes/CVSS.CPP */

long BSTRToNewLPTSTR(unsigned short *bStr, char **pszStr);
long LPCTSTRToNewBSTR(unsigned short **pbStr, char const *szStr);

#endif // __CVSSITEM_H__
