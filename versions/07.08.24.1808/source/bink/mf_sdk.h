#ifndef __MF_SDK_H__
#define __MF_SDK_H__
#pragma once

/* The part of Microsoft's Media Foundation of Windows Vista that mf_player.cpp uses: the Platform SDK of the project is older. Methods that nobody calls only hold their place. */

/* ---------- headers */

#include <windows.h>
#include <unknwn.h>
#include <propidl.h>

/* ---------- constants */

#define MF_VERSION 0x00010070
#define MFSTARTUP_FULL 0

enum
{
	MEUnknown = 0,
	MEError = 1,
	MEExtendedType = 2,
	MESessionTopologySet = 101,
	MESessionTopologiesCleared,
	MESessionStarted,
	MESessionPaused,
	MESessionStopped,
	MESessionClosed,
	MESessionEnded,
	MESessionRateChanged,
	MESessionScrubSampleComplete,
	MESessionCapabilitiesChanged,
	MESessionTopologyStatus,
	MESessionNotifyPresentationTime,
	MENewPresentation,
	MELicenseAcquisitionStart,
	MELicenseAcquisitionCompleted,
	MEIndividualizationStart,
	MEIndividualizationCompleted,
	MEEnablerProgress,
	MEEnablerCompleted,
	MEPolicyError,
	MEPolicyReport,
	MEBufferingStarted,
	MEBufferingStopped,
	MEConnectStart,
	MEConnectEnd,
	MEReconnectStart,
	MEReconnectEnd,
	MEEndOfPresentation = 211,
	MEAudioSessionNameChanged = 313,
	MEAudioSessionVolumeChanged,
	MEAudioSessionDeviceRemoved,
	MEAudioSessionServerShutdown,
	MEAudioSessionGroupingParamChanged,
	MEAudioSessionIconChanged,
	MEPolicyChanged = 401,
	MEContentProtectionMessage,
	MEPolicySet
};

enum MF_OBJECT_TYPE
{
	MF_OBJECT_MEDIASOURCE = 0,
	MF_OBJECT_BYTESTREAM,
	MF_OBJECT_INVALID
};

enum
{
	MF_RESOLUTION_MEDIASOURCE = 1
};

enum MF_TOPOLOGY_TYPE
{
	MF_TOPOLOGY_OUTPUT_NODE = 0,
	MF_TOPOLOGY_SOURCESTREAM_NODE
};

enum MF_TOPOSTATUS
{
	MF_TOPOSTATUS_INVALID = 0,
	MF_TOPOSTATUS_READY = 100
};

/* ---------- types */

typedef DWORD MediaEventType;

struct MFVideoNormalizedRect
{
	float left;
	float top;
	float right;
	float bottom;
};

struct IMFAsyncResult;

struct IMFAttributes : public IUnknown
{
	virtual HRESULT __stdcall GetItem(REFGUID key, PROPVARIANT *value) = 0;
	virtual HRESULT __stdcall GetItemType(REFGUID key, long *type) = 0;
	virtual HRESULT __stdcall CompareItem(REFGUID key, PROPVARIANT const &value, BOOL *result) = 0;
	virtual HRESULT __stdcall Compare(IMFAttributes *theirs, long match_type, BOOL *result) = 0;
	virtual HRESULT __stdcall GetUINT32(REFGUID key, UINT32 *value) = 0;
	virtual HRESULT __stdcall GetUINT64(REFGUID key, UINT64 *value) = 0;
	virtual HRESULT __stdcall GetDouble(REFGUID key, double *value) = 0;
	virtual HRESULT __stdcall GetGUID(REFGUID key, GUID *value) = 0;
	virtual HRESULT __stdcall GetStringLength(REFGUID key, UINT32 *length) = 0;
	virtual HRESULT __stdcall GetString(REFGUID key, LPWSTR value, UINT32 size, UINT32 *length) = 0;
	virtual HRESULT __stdcall GetAllocatedString(REFGUID key, LPWSTR *value, UINT32 *length) = 0;
	virtual HRESULT __stdcall GetBlobSize(REFGUID key, UINT32 *size) = 0;
	virtual HRESULT __stdcall GetBlob(REFGUID key, UINT8 *buffer, UINT32 buffer_size, UINT32 *size) = 0;
	virtual HRESULT __stdcall GetAllocatedBlob(REFGUID key, UINT8 **buffer, UINT32 *size) = 0;
	virtual HRESULT __stdcall GetUnknown(REFGUID key, REFIID riid, LPVOID *object) = 0;
	virtual HRESULT __stdcall SetItem(REFGUID key, PROPVARIANT const &value) = 0;
	virtual HRESULT __stdcall DeleteItem(REFGUID key) = 0;
	virtual HRESULT __stdcall DeleteAllItems(void) = 0;
	virtual HRESULT __stdcall SetUINT32(REFGUID key, UINT32 value) = 0;
	virtual HRESULT __stdcall SetUINT64(REFGUID key, UINT64 value) = 0;
	virtual HRESULT __stdcall SetDouble(REFGUID key, double value) = 0;
	virtual HRESULT __stdcall SetGUID(REFGUID key, REFGUID value) = 0;
	virtual HRESULT __stdcall SetString(REFGUID key, LPCWSTR value) = 0;
	virtual HRESULT __stdcall SetBlob(REFGUID key, UINT8 const *buffer, UINT32 size) = 0;
	virtual HRESULT __stdcall SetUnknown(REFGUID key, IUnknown *object) = 0;
	virtual HRESULT __stdcall LockStore(void) = 0;
	virtual HRESULT __stdcall UnlockStore(void) = 0;
	virtual HRESULT __stdcall GetCount(UINT32 *count) = 0;
	virtual HRESULT __stdcall GetItemByIndex(UINT32 index, GUID *key, PROPVARIANT *value) = 0;
	virtual HRESULT __stdcall CopyAllItems(IMFAttributes *destination) = 0;
};

struct IMFActivate : public IMFAttributes
{
	/* ActivateObject and two more */
};

struct __declspec(uuid("a27003cf-2354-4f2a-8d6a-ab7cff15437e")) __declspec(novtable) IMFAsyncCallback : public IUnknown
{
	virtual HRESULT __stdcall GetParameters(DWORD *flags, DWORD *queue) = 0;
	virtual HRESULT __stdcall Invoke(IMFAsyncResult *result) = 0;
};

struct IMFMediaEvent : public IMFAttributes
{
	virtual HRESULT __stdcall GetType(MediaEventType *type) = 0;
	virtual HRESULT __stdcall GetExtendedType(GUID *type) = 0;
	virtual HRESULT __stdcall GetStatus(HRESULT *status) = 0;
	virtual HRESULT __stdcall GetValue(PROPVARIANT *value) = 0;
};

struct IMFMediaEventGenerator : public IUnknown
{
	virtual HRESULT __stdcall GetEvent(DWORD flags, IMFMediaEvent **event) = 0;
	virtual HRESULT __stdcall BeginGetEvent(IMFAsyncCallback *callback, IUnknown *state) = 0;
	virtual HRESULT __stdcall EndGetEvent(IMFAsyncResult *result, IMFMediaEvent **event) = 0;
	virtual HRESULT __stdcall QueueEvent(MediaEventType type, REFGUID extended_type, HRESULT status, PROPVARIANT const *value) = 0;
};

struct IMFMediaTypeHandler : public IUnknown
{
	virtual HRESULT __stdcall IsMediaTypeSupported(void *media_type, void **closest) = 0;
	virtual HRESULT __stdcall GetMediaTypeCount(DWORD *count) = 0;
	virtual HRESULT __stdcall GetMediaTypeByIndex(DWORD index, void **media_type) = 0;
	virtual HRESULT __stdcall SetCurrentMediaType(void *media_type) = 0;
	virtual HRESULT __stdcall GetCurrentMediaType(void **media_type) = 0;
	virtual HRESULT __stdcall GetMajorType(GUID *major_type) = 0;
};

struct IMFStreamDescriptor : public IMFAttributes
{
	virtual HRESULT __stdcall GetStreamIdentifier(DWORD *identifier) = 0;
	virtual HRESULT __stdcall GetMediaTypeHandler(IMFMediaTypeHandler **handler) = 0;
};

struct IMFPresentationDescriptor : public IMFAttributes
{
	virtual HRESULT __stdcall GetStreamDescriptorCount(DWORD *count) = 0;
	virtual HRESULT __stdcall GetStreamDescriptorByIndex(DWORD index, BOOL *selected, IMFStreamDescriptor **descriptor) = 0;
	virtual HRESULT __stdcall SelectStream(DWORD index) = 0;
	virtual HRESULT __stdcall DeselectStream(DWORD index) = 0;
	virtual HRESULT __stdcall Clone(IMFPresentationDescriptor **descriptor) = 0;
};

struct IMFTopologyNode : public IMFAttributes
{
	virtual HRESULT __stdcall SetObject(IUnknown *object) = 0;
	virtual HRESULT __stdcall GetObject(IUnknown **object) = 0;
	virtual HRESULT __stdcall GetNodeType(MF_TOPOLOGY_TYPE *type) = 0;
	virtual HRESULT __stdcall GetTopoNodeID(UINT64 *id) = 0;
	virtual HRESULT __stdcall SetTopoNodeID(UINT64 id) = 0;
	virtual HRESULT __stdcall GetInputCount(DWORD *count) = 0;
	virtual HRESULT __stdcall GetOutputCount(DWORD *count) = 0;
	virtual HRESULT __stdcall ConnectOutput(DWORD output_index, IMFTopologyNode *downstream_node, DWORD input_index_on_downstream_node) = 0;
};

struct IMFTopology : public IMFAttributes
{
	virtual HRESULT __stdcall GetTopologyID(UINT64 *id) = 0;
	virtual HRESULT __stdcall AddNode(IMFTopologyNode *node) = 0;
};

struct IMFMediaSession : public IMFMediaEventGenerator
{
	virtual HRESULT __stdcall SetTopology(DWORD flags, IMFTopology *topology) = 0;
	virtual HRESULT __stdcall ClearTopologies(void) = 0;
	virtual HRESULT __stdcall Start(GUID const *time_format, PROPVARIANT const *start_position) = 0;
	virtual HRESULT __stdcall Pause(void) = 0;
	virtual HRESULT __stdcall Stop(void) = 0;
	virtual HRESULT __stdcall Close(void) = 0;
	virtual HRESULT __stdcall Shutdown(void) = 0;
};

struct __declspec(uuid("279a808d-aec7-40c8-9c6b-a6b492c78a66")) IMFMediaSource : public IMFMediaEventGenerator
{
	virtual HRESULT __stdcall GetCharacteristics(DWORD *characteristics) = 0;
	virtual HRESULT __stdcall CreatePresentationDescriptor(IMFPresentationDescriptor **descriptor) = 0;
	virtual HRESULT __stdcall Start(IMFPresentationDescriptor *descriptor, GUID const *time_format, PROPVARIANT const *start_position) = 0;
	virtual HRESULT __stdcall Stop(void) = 0;
	virtual HRESULT __stdcall Pause(void) = 0;
	virtual HRESULT __stdcall Shutdown(void) = 0;
};

struct IMFSourceResolver : public IUnknown
{
	virtual HRESULT __stdcall CreateObjectFromURL(LPCWSTR url, DWORD flags, IUnknown *properties, MF_OBJECT_TYPE *object_type, IUnknown **object) = 0;
};

struct __declspec(uuid("a490b1e4-ab84-4d31-a1b2-181e03b1077a")) IMFVideoDisplayControl : public IUnknown
{
	virtual HRESULT __stdcall GetNativeVideoSize(SIZE *video, SIZE *aspect_ratio_video) = 0;
	virtual HRESULT __stdcall GetIdealVideoSize(SIZE *minimum, SIZE *maximum) = 0;
	virtual HRESULT __stdcall SetVideoPosition(MFVideoNormalizedRect const *source, RECT const *destination) = 0;
	virtual HRESULT __stdcall GetVideoPosition(MFVideoNormalizedRect *source, RECT *destination) = 0;
	virtual HRESULT __stdcall SetAspectRatioMode(DWORD mode) = 0;
	virtual HRESULT __stdcall GetAspectRatioMode(DWORD *mode) = 0;
	virtual HRESULT __stdcall SetVideoWindow(HWND window) = 0;
	virtual HRESULT __stdcall GetVideoWindow(HWND *window) = 0;
	virtual HRESULT __stdcall RepaintVideo(void) = 0;
};

/* ---------- prototypes */

extern "C"
{
	HRESULT __stdcall MFStartup(ULONG version, DWORD flags);
	HRESULT __stdcall MFShutdown(void);
	HRESULT __stdcall MFGetService(IUnknown *object, REFGUID service, REFIID riid, LPVOID *interface_pointer);
	HRESULT __stdcall MFCreateMediaSession(IMFAttributes *configuration, IMFMediaSession **session);
	HRESULT __stdcall MFCreateSourceResolver(IMFSourceResolver **resolver);
	HRESULT __stdcall MFCreateTopology(IMFTopology **topology);
	HRESULT __stdcall MFCreateTopologyNode(MF_TOPOLOGY_TYPE type, IMFTopologyNode **node);
	HRESULT __stdcall MFCreateAudioRendererActivate(IMFActivate **activate);
	HRESULT __stdcall MFCreateVideoRendererActivate(HWND window, IMFActivate **activate);
}

/* ---------- globals */

extern "C" IID const IID_IMFAsyncCallback;
extern "C" GUID const MR_VIDEO_RENDER_SERVICE;
extern "C" GUID const MF_EVENT_TOPOLOGY_STATUS;
extern "C" GUID const MFMediaType_Audio;
extern "C" GUID const MFMediaType_Video;
extern "C" GUID const MF_TOPONODE_SOURCE;
extern "C" GUID const MF_TOPONODE_PRESENTATION_DESCRIPTOR;
extern "C" GUID const MF_TOPONODE_STREAM_DESCRIPTOR;

#endif // __MF_SDK_H__
