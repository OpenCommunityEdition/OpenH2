#ifndef __CVSS_H__
#define __CVSS_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"

/* ---------- forward declarations */

struct IClassFactory;
struct IVSSDatabase;
struct IVSSItem;
struct IVSSItems;
class cVSSItem;
class cVSSProject;

/* ---------- classes */

/* The connection to the SourceSafe database. */
class cVSS
{
public:
	~cVSS();

	/* returns NULL or an error message, which the caller deletes */
	static char *Login(char const *pchIniPath, char const *pchUserName, char const *pchPassword);
	static bool LoadLogin(bool bSilent);
	static void Logoff(void);
	static bool LoggedOn(void);
	static cVSSItem *GetItem(char const *itemName);
	static cVSSProject *GetProject(char const *itemName);
	static cVSSItem *AddItem(char const *itemName);
	static unsigned long GetItemStatus(char const *itemName);

private:
	enum
	{
		m_kBufferSize = 1024
	};

	cVSS(IVSSDatabase *pVdb, IClassFactory *pClf);

	static void SaveLogin(char const *pchIniPath, char const *pchUserName, char const *pchPassword);

	IVSSDatabase *m_pVdb;
	IClassFactory *m_pClf;

	static boost::scoped_ptr<cVSS> m_gpcvssVSS;
};

/* A project in the SourceSafe database and the items in it. */
class cVSSProject
{
	friend class cVSS;

public:
	~cVSSProject();

	long size(void) const;
	cVSSItem *GetItem(char const *itemName) const;
	cVSSProject *GetProject(char const *itemName) const;
	unsigned long GetItemStatus(char const *itemName) const;
	cVSSItem *AddItem(char const *itemName);
	cVSSProject *AddProject(char const *itemName);

private:
	cVSSProject(IVSSItems *pItems, IVSSItem *pItem);

	IVSSItems *m_pItems;
	IVSSItem *m_pItem;
};

#endif // __CVSS_H__
