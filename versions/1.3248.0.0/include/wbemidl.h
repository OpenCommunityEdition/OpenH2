#pragma once

#include <windows.h>

typedef wchar_t *BSTR;
struct VARIANT
{
	WORD vt, reserved[3];
	union
	{
		BSTR bstrVal;
		void *record[2];
	};
};

enum
{
	CLSCTX_INPROC_SERVER = 1,
	RPC_C_AUTHN_WINNT = 10,
	RPC_C_AUTHZ_NONE = 0,
	RPC_C_AUTHN_LEVEL_CALL = 3,
	RPC_C_IMP_LEVEL_IMPERSONATE = 3,
	EOAC_NONE = 0,
	VT_BSTR = 8
};

struct IWbemClassObject : IUnknown
{
	virtual void unused_3() = 0;
	virtual HRESULT Get(LPCWSTR name, LONG flags, VARIANT *value, LONG *type, LONG *flavor) = 0;
};

struct IEnumWbemClassObject : IUnknown
{
	virtual void unused_3() = 0;
	virtual HRESULT Next(LONG timeout, ULONG count, IWbemClassObject **results, ULONG *returned) = 0;
};

struct IWbemServices : IUnknown
{
	virtual void unused_3() = 0;
	virtual void unused_4() = 0;
	virtual void unused_5() = 0;
	virtual void unused_6() = 0;
	virtual void unused_7() = 0;
	virtual void unused_8() = 0;
	virtual void unused_9() = 0;
	virtual void unused_10() = 0;
	virtual void unused_11() = 0;
	virtual void unused_12() = 0;
	virtual void unused_13() = 0;
	virtual void unused_14() = 0;
	virtual void unused_15() = 0;
	virtual void unused_16() = 0;
	virtual void unused_17() = 0;
	virtual HRESULT CreateInstanceEnum(BSTR name, LONG flags, void *context, IEnumWbemClassObject **enumerator) = 0;
};

struct __declspec(uuid("4590f811-1d3a-11d0-891f-00aa004b2e24")) WbemLocator;
struct __declspec(uuid("dc12a687-737f-11cf-884d-00aa004b2e24")) IWbemLocator : IUnknown
{
	virtual HRESULT ConnectServer(BSTR resource, BSTR user, BSTR password, BSTR locale, LONG flags, BSTR authority,
		void *context, IWbemServices **services) = 0;
};

extern "C"
{
	__declspec(dllimport) HRESULT WINAPI CoInitialize(void *);
	__declspec(dllimport) void WINAPI CoUninitialize(void);
	__declspec(dllimport) HRESULT WINAPI CoCreateInstance(REFGUID, IUnknown *, DWORD, REFIID, void **);
	__declspec(dllimport) HRESULT WINAPI CoSetProxyBlanket(IUnknown *, DWORD, DWORD, LPWSTR, DWORD, DWORD, void *, DWORD);
	__declspec(dllimport) BSTR WINAPI SysAllocString(LPCWSTR);
	__declspec(dllimport) void WINAPI SysFreeString(BSTR);
}
