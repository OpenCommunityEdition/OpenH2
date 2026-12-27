#ifndef __XHV_XBOX_H__
#define __XHV_XBOX_H__
#pragma once

/* The part of the Xbox SDK's xhv.h (the high-level voice library) that the game uses. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	XHV_MAX_LOCAL_TALKERS = 4,
	XHV_PLAYBACK_TO_SPEAKERS = XHV_MAX_LOCAL_TALKERS,
	XHV_PLAYBACK_PRIORITY_MAX = 0,
	XHV_PLAYBACK_PRIORITY_MIN = 0xFFFF,
	XHV_PLAYBACK_PRIORITY_NEVER = 0xFFFFFFFF
};

enum _XHV_VOICE_COMMUNICATOR_STATUS
{
	XHV_VOICE_COMMUNICATOR_STATUS_INSERTED = 0,
	XHV_VOICE_COMMUNICATOR_STATUS_REMOVED
};

/* ---------- macros */

#define XHV_VOICE_MASK_PARAM_DISABLED (-1.0f)
#define XHV_VOICE_MASK_NONE { XHV_VOICE_MASK_PARAM_DISABLED, XHV_VOICE_MASK_PARAM_DISABLED, XHV_VOICE_MASK_PARAM_DISABLED, XHV_VOICE_MASK_PARAM_DISABLED }
#define XHV_VOICE_MASK_ANONYMOUS { 0.95f, 0.50f, 0.35f, XHV_VOICE_MASK_PARAM_DISABLED }

/* ---------- types */

typedef void *XHV_PROCESSING_MODE;

struct XHVEngine;
struct _DSEFFECTIMAGEDESC;
struct _DSMIXBINS;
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
	dword dwOutOfSyncThreshold;
	int bCustomVADProvided;
	int bHeadphoneAlwaysOn;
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
	virtual long __stdcall MicrophoneRawDataReady(dword dwLocalPort, dword dwSize, void *pData, int *pVoiceDetected) = 0;
	virtual long __stdcall VoiceMailDataReady(dword dwLocalPort, dword dwDuration, dword dwSize) = 0;
	virtual long __stdcall VoiceMailStopped(dword dwLocalPort) = 0;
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
	long __stdcall XHVEngine_GetRemoteTalkers(XHVEngine *pThis, dword *pdwRemoteTalkersCount, _XUID *pxuidRemoteTalkers);
	long __stdcall XHVEngine_SubmitIncomingVoicePacket(XHVEngine *pThis, _XUID xuidRemoteTalker, void *pvData, dword dwSize);
	int __stdcall XHVEngine_IsTalking(XHVEngine *pThis, _XUID xuidRemoteTalker);
	long __stdcall XHVEngine_SetMixBinMapping(XHVEngine *pThis, _XUID xuidRemoteTalker, dword dwLocalPort, _DSMIXBINS const *pMixBins);
	long __stdcall XHVEngine_SetMixBinVolumes(XHVEngine *pThis, _XUID xuidRemoteTalker, _DSMIXBINS const *pMixBins);
	long __stdcall XHVEngine_SetPlaybackPriority(XHVEngine *pThis, _XUID xuidRemoteTalker, dword dwLocalPort, dword playbackPriority);
	long __stdcall XHVEngine_SetMaxPlaybackStreamsCount(XHVEngine *pThis, dword dwStreamsCount);
	long __stdcall XHVEngine_VoiceMailRecord(XHVEngine *pThis, dword dwLocalPort, dword dwMaxTimeMs, dword dwOutputBufferSize, byte *pbOutputBuffer);
	long __stdcall XHVEngine_VoiceMailPlay(XHVEngine *pThis, dword dwLocalPort, dword dwInputBufferSize, byte const *pbInputBuffer, int bOutputToSpeakers);
	long __stdcall XHVEngine_VoiceMailStop(XHVEngine *pThis, dword dwLocalPort);

	extern XHV_PROCESSING_MODE const _xhv_inactive_mode;
	extern XHV_PROCESSING_MODE const _xhv_loopback_mode;
	extern XHV_PROCESSING_MODE const _xhv_voicechat_mode;
	extern XHV_PROCESSING_MODE const _xhv_voicemail_mode;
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

	long __stdcall GetRemoteTalkers(dword *pdwRemoteTalkersCount, _XUID *pxuidRemoteTalkers)
	{
		return XHVEngine_GetRemoteTalkers(this, pdwRemoteTalkersCount, pxuidRemoteTalkers);
	}

	long __stdcall SubmitIncomingVoicePacket(_XUID xuidRemoteTalker, void *pvData, dword dwSize)
	{
		return XHVEngine_SubmitIncomingVoicePacket(this, xuidRemoteTalker, pvData, dwSize);
	}

	int __stdcall IsTalking(_XUID xuidRemoteTalker)
	{
		return XHVEngine_IsTalking(this, xuidRemoteTalker);
	}

	long __stdcall SetMixBinMapping(_XUID xuidRemoteTalker, dword dwLocalPort, _DSMIXBINS const *pMixBins)
	{
		return XHVEngine_SetMixBinMapping(this, xuidRemoteTalker, dwLocalPort, pMixBins);
	}

	long __stdcall SetMixBinVolumes(_XUID xuidRemoteTalker, _DSMIXBINS const *pMixBins)
	{
		return XHVEngine_SetMixBinVolumes(this, xuidRemoteTalker, pMixBins);
	}

	long __stdcall SetPlaybackPriority(_XUID xuidRemoteTalker, dword dwLocalPort, dword playbackPriority)
	{
		return XHVEngine_SetPlaybackPriority(this, xuidRemoteTalker, dwLocalPort, playbackPriority);
	}

	long __stdcall SetMaxPlaybackStreamsCount(dword dwStreamsCount)
	{
		return XHVEngine_SetMaxPlaybackStreamsCount(this, dwStreamsCount);
	}

	long __stdcall VoiceMailRecord(dword dwLocalPort, dword dwMaxTimeMs, dword dwOutputBufferSize, byte *pbOutputBuffer)
	{
		return XHVEngine_VoiceMailRecord(this, dwLocalPort, dwMaxTimeMs, dwOutputBufferSize, pbOutputBuffer);
	}

	long __stdcall VoiceMailPlay(dword dwLocalPort, dword dwInputBufferSize, byte const *pbInputBuffer, int bOutputToSpeakers)
	{
		return XHVEngine_VoiceMailPlay(this, dwLocalPort, dwInputBufferSize, pbInputBuffer, bOutputToSpeakers);
	}

	long __stdcall VoiceMailStop(dword dwLocalPort)
	{
		return XHVEngine_VoiceMailStop(this, dwLocalPort);
	}
};

#endif // __XHV_XBOX_H__
