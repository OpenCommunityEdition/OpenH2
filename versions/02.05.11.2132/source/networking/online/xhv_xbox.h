#ifndef __XHV_XBOX_H__
#define __XHV_XBOX_H__
#pragma once

/* The part of the Xbox SDK's xhv.h (the high-level voice library) that the game uses. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	XHV_MAX_LOCAL_TALKERS = 4
};

enum _XHV_VOICE_COMMUNICATOR_STATUS
{
	XHV_VOICE_COMMUNICATOR_STATUS_INSERTED = 0,
	XHV_VOICE_COMMUNICATOR_STATUS_REMOVED
};

/* ---------- macros */

#define XHV_VOICE_MASK_PARAM_DISABLED (-1.0f)

/* ---------- types */

typedef void *XHV_PROCESSING_MODE;

struct XHVEngine;
struct _DSEFFECTIMAGEDESC;
struct _XHV_SR_ITEM;

#pragma pack(push, 4)
struct _XUID
{
	unsigned __int64 qwUserID;
	dword dwUserFlags;
};
#pragma pack(pop)

struct _XHV_VOICE_MASK
{
	real fSpecEnergyWeight;
	real fPitchScale;
	real fWhisperValue;
	real fRoboticValue;
};

struct _XHV_RUNTIME_PARAMS
{
	dword dwMaxRemoteTalkers;
	dword dwMaxLocalTalkers;
	dword dwMaxCompressedBuffers;
	dword dwFlags;
	_DSEFFECTIMAGEDESC *pEffectImageDesc;
	dword dwEffectsStartIndex;
};

struct _XHV_LOCAL_TALKER_STATUS
{
	_XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus;
	int bIsTalking;
};

/* what the title implements to be told about events */
struct __declspec(novtable) ITitleXHV
{
	virtual long __stdcall LocalChatDataReady(dword dwLocalPort, dword dwSize, void *pData) = 0;
	virtual long __stdcall CommunicatorStatusUpdate(dword dwLocalPort, _XHV_VOICE_COMMUNICATOR_STATUS communicatorStatus) = 0;
	virtual long __stdcall SpeechRecognized(dword dwLocalPort, _XHV_SR_ITEM *pSRArray, dword dwSRItemsCount) = 0;
};

/* ---------- prototypes */

extern "C"
{
	long __stdcall XHVEngineCreate(_XHV_RUNTIME_PARAMS *pParams, XHVEngine **ppEngine);
	dword __stdcall XHVEngine_Release(XHVEngine *pThis);
	long __stdcall XHVEngine_EnableProcessingMode(XHVEngine *pThis, XHV_PROCESSING_MODE processingMode);
	long __stdcall XHVEngine_SetCallbackInterface(XHVEngine *pThis, ITitleXHV *pITitleXHV);
	long __stdcall XHVEngine_DoWork(XHVEngine *pThis);
	long __stdcall XHVEngine_RegisterLocalTalker(XHVEngine *pThis, dword dwLocalPort);
	long __stdcall XHVEngine_UnregisterLocalTalker(XHVEngine *pThis, dword dwLocalPort);
	long __stdcall XHVEngine_SetProcessingMode(XHVEngine *pThis, dword dwLocalPort, XHV_PROCESSING_MODE processingMode);
	long __stdcall XHVEngine_SetVoiceMask(XHVEngine *pThis, dword dwLocalPort, _XHV_VOICE_MASK const *pVoiceMask);
	long __stdcall XHVEngine_GetLocalTalkerStatus(XHVEngine *pThis, dword dwLocalPort, _XHV_LOCAL_TALKER_STATUS *pLocalTalkerStatus);
	long __stdcall XHVEngine_RegisterRemoteTalker(XHVEngine *pThis, _XUID xuidRemoteTalker);
	long __stdcall XHVEngine_UnregisterRemoteTalker(XHVEngine *pThis, _XUID xuidRemoteTalker);
	long __stdcall XHVEngine_SubmitIncomingVoicePacket(XHVEngine *pThis, _XUID xuidRemoteTalker, void *pvData, dword dwSize);
	int __stdcall XHVEngine_IsTalking(XHVEngine *pThis, _XUID xuidRemoteTalker);
	long __stdcall XHVEngine_RegisterSpeechRecognitionBank(XHVEngine *pThis, void *pvSRBank);

	extern XHV_PROCESSING_MODE const _xhv_inactive_mode;
	extern XHV_PROCESSING_MODE const _xhv_loopback_mode;
	extern XHV_PROCESSING_MODE const _xhv_voicechat_mode;
	extern XHV_PROCESSING_MODE const _xhv_sr_mode;
}

struct XHVEngine
{
	dword __stdcall Release()
	{
		return XHVEngine_Release(this);
	}

	long __stdcall EnableProcessingMode(XHV_PROCESSING_MODE processingMode)
	{
		return XHVEngine_EnableProcessingMode(this, processingMode);
	}

	long __stdcall SetCallbackInterface(ITitleXHV *pITitleXHV)
	{
		return XHVEngine_SetCallbackInterface(this, pITitleXHV);
	}

	long __stdcall DoWork()
	{
		return XHVEngine_DoWork(this);
	}

	long __stdcall RegisterLocalTalker(dword dwLocalPort)
	{
		return XHVEngine_RegisterLocalTalker(this, dwLocalPort);
	}

	long __stdcall UnregisterLocalTalker(dword dwLocalPort)
	{
		return XHVEngine_UnregisterLocalTalker(this, dwLocalPort);
	}

	long __stdcall SetProcessingMode(dword dwLocalPort, XHV_PROCESSING_MODE processingMode)
	{
		return XHVEngine_SetProcessingMode(this, dwLocalPort, processingMode);
	}

	long __stdcall SetVoiceMask(dword dwLocalPort, _XHV_VOICE_MASK const *pVoiceMask)
	{
		return XHVEngine_SetVoiceMask(this, dwLocalPort, pVoiceMask);
	}

	long __stdcall GetLocalTalkerStatus(dword dwLocalPort, _XHV_LOCAL_TALKER_STATUS *pLocalTalkerStatus)
	{
		return XHVEngine_GetLocalTalkerStatus(this, dwLocalPort, pLocalTalkerStatus);
	}

	long __stdcall RegisterRemoteTalker(_XUID xuidRemoteTalker)
	{
		return XHVEngine_RegisterRemoteTalker(this, xuidRemoteTalker);
	}

	long __stdcall UnregisterRemoteTalker(_XUID xuidRemoteTalker)
	{
		return XHVEngine_UnregisterRemoteTalker(this, xuidRemoteTalker);
	}

	long __stdcall SubmitIncomingVoicePacket(_XUID xuidRemoteTalker, void *pvData, dword dwSize)
	{
		return XHVEngine_SubmitIncomingVoicePacket(this, xuidRemoteTalker, pvData, dwSize);
	}

	int __stdcall IsTalking(_XUID xuidRemoteTalker)
	{
		return XHVEngine_IsTalking(this, xuidRemoteTalker);
	}

	long __stdcall RegisterSpeechRecognitionBank(void *pvSRBank)
	{
		return XHVEngine_RegisterSpeechRecognitionBank(this, pvSRBank);
	}
};

#endif // __XHV_XBOX_H__
