#ifndef __SOUND_DSOUND_PC_SOURCE_WMA_H__
#define __SOUND_DSOUND_PC_SOURCE_WMA_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include <mmsystem.h>
#include <mmreg.h>
#include <dmo.h>

/* ---------- constants */

enum
{
	k_wma_decode_buffer_size = 0x40000,
	k_wma_input_buffer_count = 3,
	k_maximum_wma_format_size = 256
};

/* ---------- classes */

/* Hands a piece of memory to the decoder. The name is that of the program, the names of the members are not. */
class CHandlingMediaBuffer : public IMediaBuffer
{
public:
	CHandlingMediaBuffer()
	{
		m_reference_count = 0;
	}

	STDMETHOD(QueryInterface)(REFIID interface_id, void **object);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(SetLength)(DWORD length);
	STDMETHOD(GetMaxLength)(DWORD *maximum_length);
	STDMETHOD(GetBufferAndLength)(BYTE **buffer, DWORD *length);

	HRESULT STDMETHODCALLTYPE get_length(DWORD *length);
	void set_buffer(void *buffer, unsigned long length, unsigned long maximum_length);
	bool is_free() const;

private:
	BYTE *m_buffer;
	DWORD m_maximum_length;
	DWORD m_length;
	LONG m_reference_count;
};

/* what stands in front of the data of a WMA sound; it is the media type of the decoder with 32-bit addresses */
struct s_wma_sound_header
{
	GUID major_type;
	GUID sub_type;
	BOOL fixed_size_samples;
	BOOL temporal_compression;
	unsigned long sample_size;
	GUID format_type;
	unsigned long format_size;
};

/* Decodes a WMA sound with the decoder of Windows. The names of the class and of attach, reset and get_data are those of the program. */
class c_decompress_wma
{
public:
	c_decompress_wma();
	~c_decompress_wma();

	bool initialize(WAVEFORMATEX const *input_format, WAVEFORMATEX const *output_format);
	void attach(void *data, unsigned long size);
	void detach();
	void reset();
	unsigned long get_data(unsigned long request, byte *buffer);
	WAVEFORMATEX const *get_format() const;

	static void debug_print(c_decompress_wma const *decompress_wma, char const *format, ...);

private:
	void process_input();
	void process_output();

	byte *m_data;
	unsigned long m_size;
	IMediaObject *m_decoder;
	WAVEFORMATEX *m_wfex;
	unsigned long m_consumed;
	bool m_needs_input;
	byte m_decoded_data[k_wma_decode_buffer_size];
	unsigned long m_decoded;
	CHandlingMediaBuffer m_input_buffers[k_wma_input_buffer_count];
	unsigned long m_input_offset;
	s_wma_sound_header m_header;
	byte m_format[k_maximum_wma_format_size];
};

#endif // __SOUND_DSOUND_PC_SOURCE_WMA_H__
