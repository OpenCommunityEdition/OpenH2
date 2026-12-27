#pragma once

#include <windows.h>

struct DIDEVICEINSTANCEA
{
	DWORD dwSize;
	GUID guidInstance;
	GUID guidProduct;
};
typedef DIDEVICEINSTANCEA DIDEVICEINSTANCE;

struct DIJOYSTATE2
{
	long lX, lY, lZ;
	long lRx, lRy, lRz;
	long rglSlider[2];
	DWORD rgdwPOV[4];
	BYTE rgbButtons[128];
	long velocity[8];
	long acceleration[8];
	long force[8];
};

static_assert(sizeof(DIJOYSTATE2) == 0x110);
enum { ERROR_DEVICE_NOT_CONNECTED = 1167, ERROR_GEN_FAILURE = 31, ERROR_INVALID_HANDLE = 6 };
enum { DI_OK = 0, DIENUM_STOP = 0, DI8DEVCLASS_GAMECTRL = 4, DIEDFL_ALLDEVICES = 0 };

enum : long
{
	DIERR_INVALIDPARAM = (long)0x80070057,
	DIERR_NOINTERFACE = (long)0x80004002,
	DIERR_GENERIC = (long)0x80004005,
	DIERR_OUTOFMEMORY = (long)0x8007000e,
	DIERR_UNSUPPORTED = (long)0x80004001,
	DIERR_OLDDIRECTINPUTVERSION = (long)0x8007047e,
	DIERR_BETADIRECTINPUTVERSION = (long)0x80070481,
	DIERR_BADDRIVERVER = (long)0x80070077,
	DIERR_DEVICENOTREG = (long)0x80040154,
	DIERR_OBJECTNOTFOUND = (long)0x80070002,
	DIERR_NOTINITIALIZED = (long)0x80070015,
	DIERR_ALREADYINITIALIZED = (long)0x800704df,
	DIERR_NOAGGREGATION = (long)0x80040110,
	DIERR_OTHERAPPHASPRIO = (long)0x80070005,
	DIERR_INPUTLOST = (long)0x8007001e,
	DIERR_ACQUIRED = (long)0x800700aa,
	DIERR_NOTACQUIRED = (long)0x8007000c,
	DIERR_INSUFFICIENTPRIVS = (long)0x80040200,
	DIERR_DEVICEFULL,
	DIERR_MOREDATA,
	DIERR_NOTDOWNLOADED,
	DIERR_HASEFFECTS,
	DIERR_NOTEXCLUSIVEACQUIRED,
	DIERR_INCOMPLETEEFFECT,
	DIERR_NOTBUFFERED,
	DIERR_EFFECTPLAYING,
	DIERR_UNPLUGGED,
	DIERR_REPORTFULL,
	DIERR_MAPFILEFAIL
};

struct DIPROPHEADER
{
	DWORD dwSize;
	DWORD dwHeaderSize;
	DWORD dwObj;
	DWORD dwHow;
};

struct DIPROPDWORD
{
	DIPROPHEADER diph;
	DWORD dwData;
};

enum { DIMOFS_Z = 8, DIPH_BYOFFSET = 1, DIPROP_GRANULARITY = 3 };

struct IDirectInputDevice8 : IUnknown
{
	virtual void unused_3() = 0;
	virtual void unused_4() = 0;
	virtual long GetProperty(size_t property, struct DIPROPHEADER *header) = 0;
	virtual void unused_6() = 0;
	virtual long Acquire() = 0;
	virtual long Unacquire() = 0;
	virtual HRESULT GetDeviceState(DWORD size, void *state) = 0;
	virtual void unused_10() = 0;
	virtual long SetDataFormat(struct DIDATAFORMAT const *format) = 0;
	virtual void unused_12() = 0;
	virtual long SetCooperativeLevel(void *window, DWORD flags) = 0;
	virtual void unused_14() = 0;
	virtual void unused_15() = 0;
	virtual void unused_16() = 0;
	virtual void unused_17() = 0;
	virtual void unused_18() = 0;
	virtual void unused_19() = 0;
	virtual void unused_20() = 0;
	virtual void unused_21() = 0;
	virtual void unused_22() = 0;
	virtual void unused_23() = 0;
	virtual void unused_24() = 0;
	virtual HRESULT Poll() = 0;
};

struct IDirectInput8 : IUnknown
{
	virtual long CreateDevice(GUID const &guid, IDirectInputDevice8 **device, void *outer) = 0;
	virtual HRESULT EnumDevices(DWORD device_class, BOOL (CALLBACK *callback)(DIDEVICEINSTANCE const *, void *), void *context, DWORD flags) = 0;
};

extern "C" GUID const GUID_SysMouse;
extern "C" DIDATAFORMAT const c_dfDIMouse2;
extern "C" DIDATAFORMAT const c_dfDIJoystick2;

struct DIMOUSESTATE2
{
	LONG lX, lY, lZ;
	BYTE rgbButtons[8];
};

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
extern "C" GUID const IID_IDirectInput8;
enum { DISCL_EXCLUSIVE = 1, DISCL_NONEXCLUSIVE = 2, DISCL_FOREGROUND = 4 };
