#ifndef __XHV2_H__
#define __XHV2_H__
#pragma once

/* The voice engine of Games for Windows - LIVE. The name of this file is ours. xlive.dll exports XHVCreateEngine by ordinal (5008); the public documentation has the names of the interface and of its functions. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

enum e_xhv_processing_mode
{
	_xhv_processing_mode_loopback = 1,
	_xhv_processing_mode_voice_chat
};

enum e_xhv_lock_type
{
	_xhv_lock = 0,
	_xhv_try_lock,
	_xhv_unlock
};

/* ---------- forward declarations */

struct HWND__;

/* ---------- types */

struct s_xhv_init_parameters
{
	unsigned long maximum_remote_talker_count;
	unsigned long maximum_local_talker_count;
	e_xhv_processing_mode const *local_talker_enabled_modes;
	unsigned long local_talker_enabled_mode_count;
	e_xhv_processing_mode const *remote_talker_enabled_modes;
	unsigned long remote_talker_enabled_mode_count;
	int custom_voice_activity_detection_provided;
	int relax_privileges;
	void *microphone_raw_data_ready;
	HWND__ *focus_window;
};

struct IXHV2Engine
{
	virtual long __stdcall AddRef(void) = 0;
	virtual long __stdcall Release(void) = 0;
	virtual long __stdcall Lock(e_xhv_lock_type lock_type) = 0;
	virtual long __stdcall StartLocalProcessingModes(unsigned long user_index, e_xhv_processing_mode const *processing_modes, unsigned long processing_mode_count) = 0;
	virtual long __stdcall StopLocalProcessingModes(unsigned long user_index, e_xhv_processing_mode const *processing_modes, unsigned long processing_mode_count) = 0;
	virtual long __stdcall StartRemoteProcessingModes(t_xuid remote_talker, e_xhv_processing_mode const *processing_modes, unsigned long processing_mode_count) = 0;
	virtual long __stdcall StopRemoteProcessingModes(t_xuid remote_talker, e_xhv_processing_mode const *processing_modes, unsigned long processing_mode_count) = 0;
	virtual long __stdcall SetMaxDecodePackets(unsigned long maximum_decode_packets) = 0;
	virtual long __stdcall RegisterLocalTalker(unsigned long user_index) = 0;
	virtual long __stdcall UnregisterLocalTalker(unsigned long user_index) = 0;
	virtual long __stdcall RegisterRemoteTalker(t_xuid remote_talker, void const *remote_talker_effects, void const *talker_pair_effects, void *output_voice) = 0;
	virtual long __stdcall UnregisterRemoteTalker(t_xuid remote_talker) = 0;
	virtual long __stdcall GetRemoteTalkers(unsigned long *remote_talker_count, t_xuid *remote_talkers) = 0;
	virtual int __stdcall IsHeadsetPresent(unsigned long user_index) = 0;
	virtual int __stdcall IsLocalTalking(unsigned long user_index) = 0;
	virtual int __stdcall IsRemoteTalking(t_xuid remote_talker) = 0;
	virtual unsigned long __stdcall GetDataReadyFlags(void) = 0;
	virtual long __stdcall GetLocalChatData(unsigned long user_index, byte *data, unsigned long *data_size, unsigned long *packet_count) = 0;
	virtual long __stdcall SetPlaybackPriority(t_xuid remote_talker, unsigned long user_index, long playback_priority) = 0;
	virtual long __stdcall SubmitIncomingChatData(t_xuid remote_talker, byte const *data, unsigned long *data_size) = 0;
};

/* ---------- prototypes */

extern "C" long __stdcall XHVCreateEngine(s_xhv_init_parameters *parameters, void **worker_thread, IXHV2Engine **engine);

#endif // __XHV2_H__
