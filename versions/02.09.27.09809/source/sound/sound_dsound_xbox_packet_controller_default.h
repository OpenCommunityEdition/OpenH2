#ifndef __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_DEFAULT_H__
#define __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_DEFAULT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_dsound_xbox_packet_controller.h"

/* ---------- forward declarations */

struct _XMEDIAPACKET;
class c_platform_source_datum;
class c_sound_cache_debugger;

/* ---------- classes */

/* One packet for every chunk of a sound, straight from the sound cache. */
class c_platform_source_packet_controller_default : public c_platform_source_packet_controller
{
public:
	virtual void set_owner(c_platform_source_datum *owner);
	virtual void notify_first_packet(c_platform_source_datum *owner);
	virtual void debug_hardware_references(c_platform_source_datum *owner, c_sound_cache_debugger *debugger);
	virtual bool acquire_packet(c_platform_source_datum *owner, _XMEDIAPACKET *out_packet);
	virtual void success_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet);
	virtual void failed_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet);
	virtual void finished_packet(c_platform_source_datum *owner, void *packet_context, unsigned long status);
	virtual void flush();
	virtual bool more_sound_data_available(c_platform_source_datum *owner, bool more_packets_queued);
};

#endif // __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_DEFAULT_H__
