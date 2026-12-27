#ifndef __SSAUTO_H__
#define __SSAUTO_H__
#pragma once

/* The parts of the automation interfaces of Visual SourceSafe that the programs use. The places of the other functions in the
	virtual tables are only counted. */

/* ---------- headers */

#include <oaidl.h>

/* ---------- constants */

/* VSSFlags */
enum
{
	VSSFLAG_GETYES = 0x4000000,
	VSSFLAG_CHKEXCLUSIVEYES = 0x10000000,
	VSSFLAG_CHKEXCLUSIVENO = 0x20000000
};

/* VSSFileStatus */
enum
{
	VSSFILE_NOTCHECKEDOUT = 0,
	VSSFILE_CHECKEDOUT,
	VSSFILE_CHECKEDOUT_ME
};

/* VSSItemType */
enum
{
	VSSITEM_PROJECT = 0,
	VSSITEM_FILE
};

/* ---------- forward declarations */

struct IVSSItems;

/* ---------- interfaces */

struct IVSSItem : public IDispatch
{
	virtual HRESULT STDMETHODCALLTYPE get_Spec(BSTR *spec) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_Binary(VARIANT_BOOL *binary) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_9(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_10(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_11(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_Type(int *type) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_LocalSpec(BSTR *local_path) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_14(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_Name(BSTR *name) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_16(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_17(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_VersionNumber(long *version_number) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_Items(VARIANT_BOOL include_deleted, IVSSItems **items) = 0;
	virtual HRESULT STDMETHODCALLTYPE Get(BSTR *local_path, long flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE Checkout(BSTR comment, BSTR local_path, long flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE Checkin(BSTR comment, BSTR local_path, long flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE UndoCheckout(BSTR local_path, long flags) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_IsCheckedOut(long *status) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_25(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_IsDifferent(BSTR local_path, VARIANT_BOOL *different) = 0;
	virtual HRESULT STDMETHODCALLTYPE Add(BSTR local_path, BSTR comment, long flags, IVSSItem **item) = 0;
	virtual HRESULT STDMETHODCALLTYPE NewSubproject(BSTR name, BSTR comment, IVSSItem **item) = 0;
};

struct IVSSItems : public IDispatch
{
	virtual HRESULT STDMETHODCALLTYPE get_Count(long *count) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_Item(VARIANT item, IVSSItem **result) = 0;
};

struct IVSSDatabase : public IDispatch
{
	virtual HRESULT STDMETHODCALLTYPE Open(BSTR ini_path, BSTR user_name, BSTR password) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_8(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_9(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_10(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_11(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE unused_12(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE get_VSSItem(BSTR path, VARIANT_BOOL deleted, IVSSItem **item) = 0;
};

#endif // __SSAUTO_H__
