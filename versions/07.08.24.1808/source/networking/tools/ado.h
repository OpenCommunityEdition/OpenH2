#ifndef __ADO_H__
#define __ADO_H__
#pragma once

/* The part of Microsoft ActiveX Data Objects that sql_client.cpp uses. The original imports the type library msado15.dll, from which
the compiler makes such a header; the functions of the interfaces that nothing calls are only there for their places. */

/* ---------- headers */

#include "cseries/system_headers.h"
#include <objbase.h>
#include <comdef.h>

/* ---------- constants */

enum
{
	adConnectUnspecified = -1,
	adCmdText = 1,
	adErrObjectClosed = 3704
};

/* ---------- interfaces */

struct __declspec(uuid("00000514-0000-0010-8000-00aa006d2ea4")) Connection;
struct __declspec(uuid("00000507-0000-0010-8000-00aa006d2ea4")) Command;
struct __declspec(uuid("00000535-0000-0010-8000-00aa006d2ea4")) Recordset;

struct __declspec(uuid("00000501-0000-0010-8000-00aa006d2ea4")) Errors;
struct __declspec(uuid("00000515-0000-0010-8000-00aa006d2ea4")) Connection15;
struct __declspec(uuid("00000550-0000-0010-8000-00aa006d2ea4")) _Connection;
struct __declspec(uuid("00000508-0000-0010-8000-00aa006d2ea4")) Command15;
struct __declspec(uuid("b08400bd-f9d1-4d02-b856-71d5dba123e9")) _Command;
struct __declspec(uuid("0000050e-0000-0010-8000-00aa006d2ea4")) Recordset15;
struct __declspec(uuid("00000556-0000-0010-8000-00aa006d2ea4")) _Recordset;

_COM_SMARTPTR_TYPEDEF(Errors, __uuidof(Errors));
_COM_SMARTPTR_TYPEDEF(_Connection, __uuidof(_Connection));
_COM_SMARTPTR_TYPEDEF(_Command, __uuidof(_Command));
_COM_SMARTPTR_TYPEDEF(_Recordset, __uuidof(_Recordset));

struct Errors : IDispatch
{
	HRESULT Clear();

	virtual HRESULT __stdcall get_Count(long *count) = 0;
	virtual HRESULT __stdcall raw__NewEnum(IUnknown **object) = 0;
	virtual HRESULT __stdcall raw_Refresh() = 0;
	virtual HRESULT __stdcall get_Item(VARIANT index, IDispatch **object) = 0;
	virtual HRESULT __stdcall raw_Clear() = 0;
};

struct Connection15 : IDispatch
{
	__declspec(property(get = GetErrors)) ErrorsPtr Errors;

	HRESULT Close();
	HRESULT Open(_bstr_t ConnectionString, _bstr_t UserID, _bstr_t Password, long Options);
	ErrorsPtr GetErrors();

	virtual HRESULT __stdcall get_Properties(IDispatch **object) = 0;
	virtual HRESULT __stdcall get_ConnectionString(BSTR *string) = 0;
	virtual HRESULT __stdcall put_ConnectionString(BSTR string) = 0;
	virtual HRESULT __stdcall get_CommandTimeout(long *timeout) = 0;
	virtual HRESULT __stdcall put_CommandTimeout(long timeout) = 0;
	virtual HRESULT __stdcall get_ConnectionTimeout(long *timeout) = 0;
	virtual HRESULT __stdcall put_ConnectionTimeout(long timeout) = 0;
	virtual HRESULT __stdcall get_Version(BSTR *string) = 0;
	virtual HRESULT __stdcall raw_Close() = 0;
	virtual HRESULT __stdcall raw_Execute(BSTR CommandText, VARIANT *RecordsAffected, long Options, _Recordset **recordset) = 0;
	virtual HRESULT __stdcall raw_BeginTrans(long *TransactionLevel) = 0;
	virtual HRESULT __stdcall raw_CommitTrans() = 0;
	virtual HRESULT __stdcall raw_RollbackTrans() = 0;
	virtual HRESULT __stdcall raw_Open(BSTR ConnectionString, BSTR UserID, BSTR Password, long Options) = 0;
	virtual HRESULT __stdcall get_Errors(struct Errors **object) = 0;
};

struct _Connection : Connection15
{
};

struct Command15 : IDispatch
{
	__declspec(property(put = PutCommandText)) _bstr_t CommandText;

	void PutRefActiveConnection(_Connection *connection);
	void PutCommandText(_bstr_t text);
	_RecordsetPtr Execute(VARIANT *RecordsAffected, VARIANT *Parameters, long Options);

	virtual HRESULT __stdcall get_Properties(IDispatch **object) = 0;
	virtual HRESULT __stdcall get_ActiveConnection(_Connection **connection) = 0;
	virtual HRESULT __stdcall putref_ActiveConnection(_Connection *connection) = 0;
	virtual HRESULT __stdcall put_ActiveConnection(VARIANT connection) = 0;
	virtual HRESULT __stdcall get_CommandText(BSTR *text) = 0;
	virtual HRESULT __stdcall put_CommandText(BSTR text) = 0;
	virtual HRESULT __stdcall get_CommandTimeout(long *timeout) = 0;
	virtual HRESULT __stdcall put_CommandTimeout(long timeout) = 0;
	virtual HRESULT __stdcall get_Prepared(VARIANT_BOOL *prepared) = 0;
	virtual HRESULT __stdcall put_Prepared(VARIANT_BOOL prepared) = 0;
	virtual HRESULT __stdcall raw_Execute(VARIANT *RecordsAffected, VARIANT *Parameters, long Options, _Recordset **recordset) = 0;
};

struct _Command : Command15
{
};

struct Recordset15 : IDispatch
{
	__declspec(property(get = GetEndOfFile)) VARIANT_BOOL EndOfFile;

	VARIANT_BOOL GetEndOfFile();
	HRESULT Close();
	HRESULT MoveNext();
	HRESULT MoveFirst();

	virtual HRESULT __stdcall get_Properties(IDispatch **object) = 0;
	virtual HRESULT __stdcall get_AbsolutePosition(long *position) = 0;
	virtual HRESULT __stdcall put_AbsolutePosition(long position) = 0;
	virtual HRESULT __stdcall putref_ActiveConnection(IDispatch *connection) = 0;
	virtual HRESULT __stdcall put_ActiveConnection(VARIANT connection) = 0;
	virtual HRESULT __stdcall get_ActiveConnection(VARIANT *connection) = 0;
	virtual HRESULT __stdcall get_BOF(VARIANT_BOOL *result) = 0;
	virtual HRESULT __stdcall get_Bookmark(VARIANT *bookmark) = 0;
	virtual HRESULT __stdcall put_Bookmark(VARIANT bookmark) = 0;
	virtual HRESULT __stdcall get_CacheSize(long *size) = 0;
	virtual HRESULT __stdcall put_CacheSize(long size) = 0;
	virtual HRESULT __stdcall get_CursorType(long *type) = 0;
	virtual HRESULT __stdcall put_CursorType(long type) = 0;
	virtual HRESULT __stdcall get_EndOfFile(VARIANT_BOOL *result) = 0;
	virtual HRESULT __stdcall get_Fields(IDispatch **object) = 0;
	virtual HRESULT __stdcall get_LockType(long *type) = 0;
	virtual HRESULT __stdcall put_LockType(long type) = 0;
	virtual HRESULT __stdcall get_MaxRecords(long *count) = 0;
	virtual HRESULT __stdcall put_MaxRecords(long count) = 0;
	virtual HRESULT __stdcall get_RecordCount(long *count) = 0;
	virtual HRESULT __stdcall putref_Source(IDispatch *source) = 0;
	virtual HRESULT __stdcall put_Source(BSTR source) = 0;
	virtual HRESULT __stdcall get_Source(VARIANT *source) = 0;
	virtual HRESULT __stdcall raw_AddNew(VARIANT FieldList, VARIANT Values) = 0;
	virtual HRESULT __stdcall raw_CancelUpdate() = 0;
	virtual HRESULT __stdcall raw_Close() = 0;
	virtual HRESULT __stdcall raw_Delete(long AffectRecords) = 0;
	virtual HRESULT __stdcall raw_GetRows(long Rows, VARIANT Start, VARIANT Fields, VARIANT *result) = 0;
	virtual HRESULT __stdcall raw_Move(long NumRecords, VARIANT Start) = 0;
	virtual HRESULT __stdcall raw_MoveNext() = 0;
	virtual HRESULT __stdcall raw_MovePrevious() = 0;
	virtual HRESULT __stdcall raw_MoveFirst() = 0;
};

struct _Recordset : Recordset15
{
};

/* ---------- inline functions */

inline HRESULT Errors::Clear()
{
	HRESULT _hr = raw_Clear();
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

inline HRESULT Connection15::Close()
{
	HRESULT _hr = raw_Close();
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

inline HRESULT Connection15::Open(_bstr_t ConnectionString, _bstr_t UserID, _bstr_t Password, long Options)
{
	HRESULT _hr = raw_Open(ConnectionString, UserID, Password, Options);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

inline ErrorsPtr Connection15::GetErrors()
{
	struct Errors *_result = 0;
	HRESULT _hr = get_Errors(&_result);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return ErrorsPtr(_result, false);
}

inline void Command15::PutRefActiveConnection(_Connection *connection)
{
	HRESULT _hr = putref_ActiveConnection(connection);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
}

inline void Command15::PutCommandText(_bstr_t text)
{
	HRESULT _hr = put_CommandText(text);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
}

inline _RecordsetPtr Command15::Execute(VARIANT *RecordsAffected, VARIANT *Parameters, long Options)
{
	struct _Recordset *_result = 0;
	HRESULT _hr = raw_Execute(RecordsAffected, Parameters, Options, &_result);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _RecordsetPtr(_result, false);
}

inline VARIANT_BOOL Recordset15::GetEndOfFile()
{
	VARIANT_BOOL _result = 0;
	HRESULT _hr = get_EndOfFile(&_result);
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _result;
}

inline HRESULT Recordset15::Close()
{
	HRESULT _hr = raw_Close();
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

inline HRESULT Recordset15::MoveNext()
{
	HRESULT _hr = raw_MoveNext();
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

inline HRESULT Recordset15::MoveFirst()
{
	HRESULT _hr = raw_MoveFirst();
	if (FAILED(_hr)) _com_issue_errorex(_hr, this, __uuidof(this));
	return _hr;
}

#endif // __ADO_H__
