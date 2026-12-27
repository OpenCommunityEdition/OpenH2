#ifndef __WINDOWS_MEDIA_INTERFACES_H__
#define __WINDOWS_MEDIA_INTERFACES_H__
#pragma once

/* What the import of sounds uses of the Windows Media Format library, declared by hand: its headers are not set up. The methods have to stay in the order of the
virtual tables; reservedN are methods that nobody here calls. */

/* ---------- headers */

#include "cseries/cseries.h"

#include <windows.h>
#include <objbase.h>

/* ---------- constants */

#define NS_E_NO_MORE_SAMPLES ((HRESULT)0xC00D0BCFL)

enum WMT_STREAM_SELECTION
{
	WMT_ON = 2
};

/* ---------- types */

typedef unsigned __int64 QWORD;

struct WM_MEDIA_TYPE
{
	GUID majortype;
	GUID subtype;
	BOOL bFixedSizeSamples;
	BOOL bTemporalCompression;
	ULONG lSampleSize;
	GUID formattype;
	IUnknown *pUnk;
	ULONG cbFormat;
	BYTE *pbFormat;
};

struct INSSBuffer : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE reserved0(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved1(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved2(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved3(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetBufferAndLength(BYTE **buffer, DWORD *length) = 0;
};

struct IWMMediaProps : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE reserved0(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetMediaType(WM_MEDIA_TYPE *type, DWORD *size) = 0;
};

struct IWMStreamConfig : public IUnknown
{
};

struct IWMProfile : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE reserved0(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved1(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved2(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved3(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved4(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved5(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetStream(DWORD index, IWMStreamConfig **stream_config) = 0;
};

struct IWMSyncReader : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE Open(WCHAR const *filename) = 0;
	virtual HRESULT STDMETHODCALLTYPE Close(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved0(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved1(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetNextSample(WORD stream_number, INSSBuffer **sample, QWORD *sample_time, QWORD *duration, DWORD *flags, DWORD *output_number, WORD *out_stream_number) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetStreamsSelected(WORD stream_count, WORD *stream_numbers, WMT_STREAM_SELECTION *selections) = 0;
	virtual HRESULT STDMETHODCALLTYPE reserved2(void) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetReadStreamSamples(WORD stream_number, BOOL compressed) = 0;
};

/* ---------- constants */

static GUID const IID_IWMProfile = { 0x96406bdb, 0x2b2b, 0x11d3, { 0xb3, 0x6b, 0x00, 0xc0, 0x4f, 0x61, 0x08, 0xff } };
static GUID const IID_IWMMediaProps = { 0x96406bce, 0x2b2b, 0x11d3, { 0xb3, 0x6b, 0x00, 0xc0, 0x4f, 0x61, 0x08, 0xff } };

/* ---------- prototypes */

extern "C" HRESULT STDMETHODCALLTYPE WMCreateSyncReader(IUnknown *certificate, DWORD rights, IWMSyncReader **reader);

#endif // __WINDOWS_MEDIA_INTERFACES_H__
