#ifndef __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_H__
#define __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct _XMEDIAPACKET;
class c_platform_source_datum;
class c_sound_cache_debugger;

/* ---------- classes */

/* Hands the packets of a sound source to its DirectSound stream. */
class c_platform_source_packet_controller
{
public:
	virtual void set_owner(c_platform_source_datum *owner) = 0;
	virtual void notify_first_packet(c_platform_source_datum *owner) = 0;
	virtual void debug_hardware_references(c_platform_source_datum *owner, c_sound_cache_debugger *debugger) = 0;
	virtual bool acquire_packet(c_platform_source_datum *owner, _XMEDIAPACKET *out_packet) = 0;
	virtual void success_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet) = 0;
	virtual void failed_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet) = 0;
	virtual void finished_packet(c_platform_source_datum *owner, void *packet_context, unsigned long status) = 0;
	virtual void flush() = 0;
	virtual bool more_sound_data_available(c_platform_source_datum *owner, bool more_packets_queued) = 0;
};

#endif // __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_H__
