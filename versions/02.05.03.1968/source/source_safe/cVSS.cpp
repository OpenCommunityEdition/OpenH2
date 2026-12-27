/* ---------- headers */

#define _WIN32_DCOM

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"
#include "source_safe/ssauto.h"

#include <comdef.h>
#include <new>
#include <ole2.h>

#include "boost/shared_ptr.hpp"
#include "cseries/cseries_errors.h"
#include "source_safe/cVSS.h"
#include "source_safe/cVSSItem.h"
#include "tag_files/files.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\source_safe\\cVSS.cpp"

enum
{
	MAXIMUM_ERROR_LENGTH = 256,
	MAXIMUM_ITEM_PATH_LENGTH = 520
};

/* the length in front of the characters, in bytes: enough for a string of multibyte characters */
#define BSTR_BYTE_LENGTH(string) (((long const *)(string))[-1])

extern "C" const CLSID CLSID_VSSApp = { 0x2A0DE0E1, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSEventHandler = { 0x783CD4EA, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSS = { 0x783CD4EB, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSEvents = { 0x2A0DE0E8, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSEventsOld = { 0x783CD4E9, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const CLSID CLSID_VSSUser = { 0x2A0DE0E5, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const CLSID CLSID_VSSDatabase = { 0x783CD4E4, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const CLSID CLSID_VSSCheckout = { 0x2A0DE0E0, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const CLSID CLSID_VSSVersion = { 0x783CD4EC, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const CLSID CLSID_VSSItem = { 0x783CD4E3, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSUsers = { 0x2A0DE0E4, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSUser = { 0x2A0DE0E3, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSDatabase = { 0x2A0DE0E2, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSDatabaseOld = { 0x783CD4E2, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSCheckout = { 0x783CD4E6, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSCheckouts = { 0x8903A770, 0xF55F, 0x11CF, { 0x92, 0x27, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSItems = { 0x783CD4E5, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSVersion = { 0x2A0DE0E9, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSVersionOld = { 0x783CD4E8, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSVersions = { 0x783CD4E7, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID IID_IVSSItem = { 0x2A0DE0E7, 0x2E9F, 0x11D0, { 0x92, 0x36, 0x00, 0xAA, 0x00, 0xA1, 0xEB, 0x95 } };
extern "C" const IID IID_IVSSItemOld = { 0x783CD4E1, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };
extern "C" const IID LIBID_SourceSafeTypeLib = { 0x783CD4E0, 0x9D54, 0x11CF, { 0xB8, 0xEE, 0x00, 0x60, 0x8C, 0xC9, 0xA7, 0x1F } };

/* ---------- globals */

boost::scoped_ptr<cVSS> cVSS::m_gpcvssVSS;

/* ---------- code */

char *cVSS::Login(char const *pchIniPath, char const *pchUserName, char const *pchPassword)
{
	CLSID clsid;
	IClassFactory *pClf;
	IVSSDatabase *pVdb;
	char *pchError;

	match_assert(THIS_FILE, 132, pchIniPath && pchUserName && pchPassword);

	_bstr_t bPath(pchIniPath);
	_bstr_t bName(pchUserName);
	_bstr_t bPasswd(pchPassword);

	Logoff();

	match_assert(THIS_FILE, 147, (!bPath) == false);
	match_assert(THIS_FILE, 148, (!bName) == false);
	match_assert(THIS_FILE, 149, (!bPasswd)== false);

	OleInitialize(NULL);

	if (CLSIDFromProgID(L"SourceSafe", &clsid) == S_OK)
	{
		if (CoGetClassObject(clsid, CLSCTX_ALL, NULL, IID_IClassFactory, (void **)&pClf) == S_OK)
		{
			if (pClf->CreateInstance(NULL, IID_IVSSDatabase, (void **)&pVdb) == S_OK)
			{
				if (pVdb->Open(bPath, bName, bPasswd) == S_OK)
				{
					match_assert(THIS_FILE, 160, !m_gpcvssVSS.get());

					m_gpcvssVSS.reset(new cVSS(pVdb, pClf));
					SaveLogin(pchIniPath, pchUserName, pchPassword);

					return NULL;
				}

				pchError = new char[MAXIMUM_ERROR_LENGTH];
				sprintf(pchError, "LOGIN FAILED! INI:%s, USER:%s, PASSWD%s", pchIniPath, pchUserName, pchPassword);
				pVdb->Release();
			}
			else
			{
				pchError = new char[MAXIMUM_ERROR_LENGTH];
				sprintf(pchError, "Could not create database instance.");
			}

			pClf->Release();
		}
		else
		{
			pchError = new char[MAXIMUM_ERROR_LENGTH];
			sprintf(pchError, "Could not get class object.");
		}
	}
	else
	{
		pchError = new char[MAXIMUM_ERROR_LENGTH];
		sprintf(pchError, "Could not initialize class id from program ID \"SourceSafe\"");
	}

	OleUninitialize();

	return pchError;
}

cVSS::cVSS(IVSSDatabase *pVdb, IClassFactory *pClf)
{
	match_assert(THIS_FILE, 208, pVdb);
	match_assert(THIS_FILE, 209, pClf);

	m_pVdb = pVdb;
	m_pClf = pClf;
}

cVSS::~cVSS()
{
	match_assert(THIS_FILE, 217, m_pVdb);
	match_assert(THIS_FILE, 218, m_pClf);

	m_pVdb->Release();
	m_pClf->Release();
}

void cVSS::SaveLogin(char const *pchIniPath, char const *pchUserName, char const *pchPassword)
{
	file_reference file;
	char file_name[k_maximum_filename_length];
	FILE *stream;

	file_reference_create_from_path(&file, "prefs\\vss_login.config", false);
	file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), file_name);

	if (!file_exists(&file))
	{
		file_create_parent_directories_if_not_present(&file);
	}

	stream = fopen(file_name, "w");
	if (stream)
	{
		char ini_path[m_kBufferSize];
		char user_name[m_kBufferSize];
		char password[m_kBufferSize];

		match_assert(THIS_FILE, 243, strlen(pchIniPath) < m_kBufferSize);
		match_assert(THIS_FILE, 244, strlen(pchUserName) < m_kBufferSize);
		match_assert(THIS_FILE, 245, strlen(pchPassword) < m_kBufferSize);

		strcpy(ini_path, pchIniPath);
		strcpy(user_name, pchUserName);
		strcpy(password, pchPassword);

		fwrite(ini_path, sizeof(char), m_kBufferSize, stream);
		fwrite(user_name, sizeof(char), m_kBufferSize, stream);
		fwrite(password, sizeof(char), m_kBufferSize, stream);
		fclose(stream);
	}
}

bool cVSS::LoadLogin(bool bSilent)
{
	file_reference file;
	char file_name[k_maximum_filename_length];
	FILE *stream;

	file_reference_create_from_path(&file, "prefs\\vss_login.config", false);
	file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), file_name);

	stream = fopen(file_name, "r");
	if (stream)
	{
		char ini_path[m_kBufferSize];
		char user_name[m_kBufferSize];
		char password[m_kBufferSize];
		char *pchError;

		fread(ini_path, sizeof(char), m_kBufferSize, stream);
		fread(user_name, sizeof(char), m_kBufferSize, stream);
		fread(password, sizeof(char), m_kBufferSize, stream);
		fclose(stream);

		pchError = Login(ini_path, user_name, password);
		if (pchError)
		{
			if (!bSilent)
			{
				error(_error_silent, pchError);
			}

			delete pchError;
		}
		else
		{
			return true;
		}
	}

	return false;
}

void cVSS::Logoff(void)
{
	m_gpcvssVSS.reset();
}

bool cVSS::LoggedOn(void)
{
	return m_gpcvssVSS.get() != NULL;
}

cVSSItem *cVSS::GetItem(char const *itemName)
{
	IVSSItem *pItem = NULL;

	match_assert(THIS_FILE, 300, itemName);

	_bstr_t bPath(itemName);
	match_assert(THIS_FILE, 303, (!bPath) == false);

	if (m_gpcvssVSS.get())
	{
		match_assert(THIS_FILE, 307, m_gpcvssVSS->m_pVdb);

		if (m_gpcvssVSS->m_pVdb->get_VSSItem(bPath, false, &pItem) == S_OK && pItem)
		{
			return new cVSSItem(pItem);
		}
	}

	return NULL;
}

cVSSProject *cVSS::GetProject(char const *itemName)
{
	IVSSItem *pItem = NULL;
	IVSSItems *pItems;

	match_assert(THIS_FILE, 321, itemName);

	_bstr_t bPath(itemName);
	match_assert(THIS_FILE, 324, (!bPath) == false);

	match_assert(THIS_FILE, 326, m_gpcvssVSS.get());
	match_assert(THIS_FILE, 327, m_gpcvssVSS->m_pVdb);

	if (m_gpcvssVSS->m_pVdb->get_VSSItem(bPath, false, &pItem) == S_OK && pItem)
	{
		if (pItem->get_Items(false, &pItems) == S_OK && pItems)
		{
			return new cVSSProject(pItems, pItem);
		}
	}

	return NULL;
}

cVSSItem *cVSS::AddItem(char const *itemName)
{
	match_assert(THIS_FILE, 345, itemName);

	if (m_gpcvssVSS.get())
	{
		match_assert(THIS_FILE, 349, m_gpcvssVSS->m_pVdb);

		char path[MAXIMUM_ITEM_PATH_LENGTH];
		csstrnzcpy(path, itemName, sizeof(path));

		boost::shared_ptr<cVSSProject> pProject;
		csstrtok_data data;
		char *pchName;

		for (pchName = csstrtok(path, "\\/", false, &data); pchName && *pchName && data.next_string && *data.next_string; pchName = csstrtok(NULL, "\\/", false, &data))
		{
			if (!pProject.get())
			{
				pProject.reset(GetProject("$/"));
			}
			else
			{
				boost::shared_ptr<cVSSProject> pSubproject(pProject->GetProject(pchName));

				if (!pSubproject.get())
				{
					pSubproject.reset(pProject->AddProject(pchName));
				}

				if (pSubproject.get())
				{
					pProject = pSubproject;
				}
			}
		}

		if (pProject.get() && pchName && *pchName)
		{
			pProject->AddItem(pchName);
		}
	}

	return NULL;
}

unsigned long cVSS::GetItemStatus(char const *itemName)
{
	unsigned long ulStatus = 0;
	IVSSItem *pItem = NULL;
	HRESULT hr;

	match_assert(THIS_FILE, 408, itemName);

	_bstr_t bPath(itemName);
	match_assert(THIS_FILE, 411, (!bPath) == false);

	match_assert(THIS_FILE, 413, m_gpcvssVSS.get());
	match_assert(THIS_FILE, 414, m_gpcvssVSS->m_pVdb);

	hr = m_gpcvssVSS->m_pVdb->get_VSSItem(bPath, false, &pItem);
	if (hr == S_OK && pItem)
	{
		ulStatus = cVSSItem(pItem).GetItemStatus();
	}

	return ulStatus;
}

long BSTRToNewLPTSTR(BSTR bStr, char **pszStr)
{
	*pszStr = new char[BSTR_BYTE_LENGTH(bStr) + 1];
	if (!*pszStr)
	{
		return E_OUTOFMEMORY;
	}

	return WideCharToMultiByte(CP_ACP, 0, bStr, -1, *pszStr, BSTR_BYTE_LENGTH(bStr) + 1, NULL, NULL) ? S_OK : E_FAIL;
}

long LPCTSTRToNewBSTR(BSTR *pbStr, char const *szStr)
{
	long length;
	wchar_t *wide_string;

	match_assert(THIS_FILE, 446, szStr != NULL);

	length = strlen(szStr);
	if (!*szStr)
	{
		*pbStr = SysAllocString(L"");
		return *pbStr ? S_OK : E_OUTOFMEMORY;
	}

	wide_string = new wchar_t[length + 1];
	if (!wide_string)
	{
		return E_OUTOFMEMORY;
	}

	if (!MultiByteToWideChar(CP_ACP, 0, szStr, length + 1, wide_string, length + 1))
	{
		delete[] wide_string;
		return E_FAIL;
	}

	*pbStr = SysAllocString(wide_string);
	if (!*pbStr)
	{
		delete[] wide_string;
		return E_OUTOFMEMORY;
	}

	delete[] wide_string;
	return S_OK;
}

cVSSProject::cVSSProject(IVSSItems *pItems, IVSSItem *pItem)
{
	m_pItems = pItems;
	m_pItem = pItem;
}

cVSSProject::~cVSSProject()
{
	m_pItems->Release();
	m_pItem->Release();
}

long cVSSProject::size(void) const
{
	long lCount;

	m_pItems->get_Count(&lCount);

	return lCount;
}

cVSSItem *cVSSProject::GetItem(char const *itemName) const
{
	IVSSItem *pItem = NULL;
	_variant_t vName(itemName);

	if (m_pItems->get_Item(vName, &pItem) == S_OK && pItem)
	{
		return new cVSSItem(pItem);
	}

	return NULL;
}

cVSSProject *cVSSProject::GetProject(char const *itemName) const
{
	IVSSItem *pItem = NULL;
	IVSSItems *pItems;
	_variant_t vName(itemName);

	if (m_pItems->get_Item(vName, &pItem) == S_OK && pItem)
	{
		if (pItem->get_Items(false, &pItems) == S_OK && pItems)
		{
			return new cVSSProject(pItems, pItem);
		}
	}

	return NULL;
}

unsigned long cVSSProject::GetItemStatus(char const *itemName) const
{
	unsigned long ulStatus = 0;
	IVSSItem *pItem = NULL;
	_variant_t vName(itemName);

	if (m_pItems->get_Item(vName, &pItem) == S_OK && pItem)
	{
		cVSSItem item(pItem);
		long lCheckedOut;

		ulStatus = FLAG(_vss_item_exists_bit);
		lCheckedOut = item.IsCheckedOut();

		SET_FLAG(ulStatus, _vss_item_checked_out_by_me_bit, lCheckedOut == VSSFILE_CHECKEDOUT_ME);
		SET_FLAG(ulStatus, _vss_item_checked_out_by_other_bit, lCheckedOut == VSSFILE_CHECKEDOUT);
		SET_FLAG(ulStatus, _vss_item_different_bit, item.IsDifferent());
		SET_FLAG(ulStatus, _vss_item_file_bit, item.IsFile());
		SET_FLAG(ulStatus, _vss_item_project_bit, !TEST_FLAG(ulStatus, _vss_item_file_bit));
		SET_FLAG(ulStatus, _vss_item_binary_bit, item.Binary());
	}

	return ulStatus;
}

cVSSItem *cVSSProject::AddItem(char const *itemName)
{
	HRESULT hr;
	IVSSItem *pItem = NULL;
	_bstr_t bPath;

	m_pItem->get_LocalSpec(&bPath.GetBSTR());
	bPath += "\\";
	bPath += itemName;

	hr = m_pItem->Add(bPath, NULL, 0, &pItem);
	if (hr == S_OK && pItem)
	{
		return new cVSSItem(pItem);
	}

	return NULL;
}

cVSSProject *cVSSProject::AddProject(char const *itemName)
{
	IVSSItem *pItem = NULL;
	IVSSItems *pItems;
	_bstr_t bName(itemName);

	if (m_pItem->NewSubproject(bName, NULL, &pItem) == S_OK && pItem)
	{
		if (pItem->get_Items(false, &pItems) == S_OK && pItems)
		{
			return new cVSSProject(pItems, pItem);
		}
	}

	return NULL;
}
