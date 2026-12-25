#ifndef __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_WMA_H__
#define __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_WMA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "sound/sound_dsound_xbox_packet_controller.h"

/* ---------- forward declarations */

struct XWmaFileMediaObject;
struct _XMEDIAPACKET;
class c_platform_source_datum;
class c_sound_cache_debugger;

/* ---------- classes */

/* Decodes the chunks of a WMA sound into packets of its own. */
class c_platform_source_packet_controller_wma : public c_platform_source_packet_controller
{
public:
	enum
	{
		k_packet_count = 2
	};

	void initialize();
	void dispose();
	void initialize_memory();
	void dispose_memory();
	bool codec_available();
	void set_packet_size(bool use_large_size);

	virtual void set_owner(c_platform_source_datum *owner);
	virtual void notify_first_packet(c_platform_source_datum *owner);
	virtual void debug_hardware_references(c_platform_source_datum *owner, c_sound_cache_debugger *debugger);
	virtual bool acquire_packet(c_platform_source_datum *owner, _XMEDIAPACKET *out_packet);
	virtual void success_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet);
	virtual void failed_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet);
	virtual void finished_packet(c_platform_source_datum *owner, void *packet_context, unsigned long status);
	virtual void flush();
	virtual bool more_sound_data_available(c_platform_source_datum *owner, bool more_packets_queued);

private:
	void create_decoder();
	unsigned long on_wma_decoder_request(unsigned long offset, unsigned long byte_count, void **out_data);
	static unsigned long __stdcall wma_decoder_callback(void *pContext, unsigned long offset, unsigned long byte_count, void **out_data);

	c_platform_source_datum *m_owner;
	XWmaFileMediaObject *m_wma_stream;
	unsigned long m_decoded_size;
	unsigned long m_packet_size;
	void *m_packet_storage;
	c_static_array<unsigned long, k_packet_count> m_packet_statuses;
};

#endif // __SOUND_DSOUND_XBOX_PACKET_CONTROLLER_WMA_H__
