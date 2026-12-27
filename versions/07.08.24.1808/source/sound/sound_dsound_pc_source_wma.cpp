/* ---------- headers */

/* in front of cseries.h: IsEqualGUID calls the real memcmp */
#include "cseries/system_headers.h"
#include <dmo.h>

#include "cseries/cseries.h"
#include "sound/sound_dsound_pc_source_wma.h"
#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_dsound_pc_source_wma.cpp"

static GUID const k_wma_decoder_class_id = { 0x2eeb4adf, 0x4578, 0x4d10, { 0xbc, 0xa7, 0xbb, 0x95, 0x5f, 0x56, 0x32, 0x0a } };
static GUID const k_wave_format_type = { 0x05589f81, 0xc356, 0x11ce, { 0xbf, 0x01, 0x00, 0xaa, 0x00, 0x55, 0x59, 0x5a } };

/* ---------- private code */

/* Chooses the first output of the decoder for the input. */
HRESULT set_decoder_types(DMO_MEDIA_TYPE const *input_type, IMediaObject **decoder)
{
	HRESULT result;
	DMO_MEDIA_TYPE mtOutput;

	if (!input_type || !decoder)
	{
		return E_INVALIDARG;
	}

	result = (*decoder)->SetInputType(0, input_type, 0);

	if (result != S_OK)
	{
		return result;
	}

	result = (*decoder)->GetOutputType(0, 0, &mtOutput);

	if (FAILED(result))
	{
		return result;
	}

	if (mtOutput.formattype != k_wave_format_type || !mtOutput.pbFormat || mtOutput.cbFormat < sizeof(WAVEFORMATEX))
	{
		return E_INVALIDARG;
	}

	result = (*decoder)->SetOutputType(0, &mtOutput, 0);

	if (result != S_OK)
	{
		return result;
	}

	if (FAILED(result))
	{
		if (*decoder)
		{
			(*decoder)->Release();
			*decoder = NULL;
		}
	}

	return result;
}

HRESULT initialize_decoder(IMediaObject **decoder, s_wma_sound_header const *header, byte *format)
{
	HRESULT result = S_OK;
	DWORD dwFlags;
	DMO_MEDIA_TYPE mtIn;

	do
	{
		mtIn.majortype = header->major_type;
		mtIn.subtype = header->sub_type;
		mtIn.formattype = header->format_type;
		mtIn.bFixedSizeSamples = header->fixed_size_samples;
		mtIn.bTemporalCompression = header->temporal_compression;
		mtIn.lSampleSize = header->sample_size;
		mtIn.pbFormat = format;
		mtIn.cbFormat = header->format_size;
		mtIn.pUnk = NULL;

		result = set_decoder_types(&mtIn, decoder);

		if (FAILED(result))
		{
			break;
		}

		result = (*decoder)->GetInputStreamInfo(0, &dwFlags);

		if (FAILED(result))
		{
			break;
		}

		if (dwFlags & DMO_INPUT_STREAMF_HOLDS_BUFFERS)
		{
			result = E_INVALIDARG;
			break;
		}
	}
	while (false);

	return result;
}

void c_decompress_wma::process_input()
{
	HRESULT result = S_OK;
	DWORD flags = DMO_INPUT_DATA_BUFFERF_SYNCPOINT;
	DWORD dwStatus;

	result = m_decoder->GetInputStatus(0, &dwStatus);

	if (FAILED(result))
	{
		match_vassert(THIS_FILE, 96, false, "false");
	}

	CHandlingMediaBuffer *buffer = NULL;

	for (unsigned long buffer_index = 0; buffer_index < k_wma_input_buffer_count; buffer_index++)
	{
		if (m_input_buffers[buffer_index].is_free())
		{
			buffer = &m_input_buffers[buffer_index];
			break;
		}
	}

	if (!buffer)
	{
		match_vassert(THIS_FILE, 113, false, "false");
	}

	unsigned long offset = m_header.format_size + m_input_offset + sizeof(s_wma_sound_header);
	unsigned long size = min(m_header.sample_size, m_size - offset);

	if (size == 0)
	{
		return;
	}

	buffer->set_buffer(offset_pointer(m_data, offset), size, size);
	result = m_decoder->ProcessInput(0, buffer, flags, 0, 0);

	if (SUCCEEDED(result))
	{
		m_input_offset += size;
	}

	if (result == S_OK)
	{
		m_needs_input = false;
	}

	if (m_size == offset)
	{
		result = m_decoder->Discontinuity(0);

		if (FAILED(result))
		{
			match_vassert(THIS_FILE, 147, false, "false");
		}
	}
}

void c_decompress_wma::process_output()
{
	DMO_OUTPUT_DATA_BUFFER OutputBufferStructs[1];
	HRESULT result = S_OK;
	DWORD dwStatus = 0;
	CHandlingMediaBuffer buffer;

	buffer.set_buffer(m_decoded_data, 0, sizeof(m_decoded_data));
	OutputBufferStructs[0].pBuffer = &buffer;
	OutputBufferStructs[0].dwStatus = 0;
	result = m_decoder->ProcessOutput(0, 1, OutputBufferStructs, &dwStatus);

	if (result != S_OK)
	{
		m_needs_input = true;
	}
	else
	{
		buffer.get_length(&m_decoded);
	}
}

STDMETHODIMP CHandlingMediaBuffer::QueryInterface(REFIID interface_id, void **object)
{
	if (interface_id == IID_IUnknown)
	{
		AddRef();
		*object = (IUnknown *)this;

		return S_OK;
	}
	else if (interface_id == IID_IMediaBuffer)
	{
		AddRef();
		*object = (IMediaBuffer *)this;

		return S_OK;
	}
	else
	{
		return E_NOINTERFACE;
	}
}

STDMETHODIMP_(ULONG) CHandlingMediaBuffer::AddRef()
{
	return InterlockedIncrement(&m_reference_count);
}

STDMETHODIMP_(ULONG) CHandlingMediaBuffer::Release()
{
	return InterlockedDecrement(&m_reference_count);
}

HRESULT STDMETHODCALLTYPE CHandlingMediaBuffer::get_length(DWORD *length)
{
	if (!length)
	{
		return E_POINTER;
	}

	*length = m_length;

	return S_OK;
}

STDMETHODIMP CHandlingMediaBuffer::SetLength(DWORD length)
{
	m_length = length;

	return S_OK;
}

STDMETHODIMP CHandlingMediaBuffer::GetMaxLength(DWORD *maximum_length)
{
	*maximum_length = m_maximum_length;

	return S_OK;
}

STDMETHODIMP CHandlingMediaBuffer::GetBufferAndLength(BYTE **buffer, DWORD *length)
{
	if (buffer)
	{
		*buffer = m_buffer;
	}

	if (length)
	{
		*length = m_length;
	}

	return S_OK;
}

void CHandlingMediaBuffer::set_buffer(void *buffer, unsigned long length, unsigned long maximum_length)
{
	m_buffer = (BYTE *)buffer;
	m_maximum_length = maximum_length;
	m_length = length;
}

bool CHandlingMediaBuffer::is_free() const
{
	return m_reference_count == 0;
}

/* ---------- public code */

c_decompress_wma::c_decompress_wma() :
	m_data(NULL),
	m_wfex(NULL),
	m_consumed(0),
	m_decoded(0)
{
	m_input_offset = 0;
}

c_decompress_wma::~c_decompress_wma()
{
	delete[] m_wfex;
}

bool c_decompress_wma::initialize(WAVEFORMATEX const *input_format, WAVEFORMATEX const *output_format)
{
	HRESULT result;

	if (output_format->wFormatTag == WAVE_FORMAT_PCM)
	{
		m_wfex = (WAVEFORMATEX *)new byte[sizeof(WAVEFORMATEX)];

		if (!m_wfex)
		{
			return false;
		}

		csmemcpy(m_wfex, output_format, sizeof(PCMWAVEFORMAT));
		m_wfex->cbSize = 0;
	}
	else
	{
		long format_size = output_format->cbSize + sizeof(WAVEFORMATEX);

		m_wfex = (WAVEFORMATEX *)new byte[sizeof(PCMWAVEFORMAT)]; /* too small, in the original too */

		if (!m_wfex)
		{
			return false;
		}

		csmemcpy(m_wfex, output_format, format_size);
	}

	result = CoCreateInstance(k_wma_decoder_class_id, NULL, CLSCTX_INPROC_SERVER, IID_IMediaObject, (void **)&m_decoder);

	if (FAILED(result))
	{
		return false;
	}

	csmemset(&m_header, 0, sizeof(m_header));
	csmemset(m_format, 0, sizeof(m_format));
	m_consumed = 0;
	m_input_offset = 0;
	m_decoded = 0;

	return true;
}

void c_decompress_wma::attach(void *data, unsigned long size)
{
	debug_print(this, "c_decompress_wma::attach: begin\n");

	m_data = (byte *)data;
	m_size = size;
	reset();

	unsigned long offset = 0;
	s_wma_sound_header ma_header_new;

	if (offset + sizeof(ma_header_new) > m_size)
	{
		match_vassert(THIS_FILE, 252, false, "Error: could not read all of ma_header_new");
		m_data = NULL;
		m_size = 0;
		return;
	}
	else
	{
		csmemcpy(&ma_header_new, offset_pointer(m_data, offset), sizeof(ma_header_new));
		offset += sizeof(ma_header_new);
	}

	byte format_new[k_maximum_wma_format_size] = { 0 };

	if (ma_header_new.format_size > sizeof(format_new) || ma_header_new.format_size < sizeof(WAVEFORMATEX))
	{
		match_vassert(THIS_FILE, 266, false, "false");
		m_data = NULL;
		m_size = 0;
		return;
	}

	if (offset + ma_header_new.format_size > m_size)
	{
		match_vassert(THIS_FILE, 274, false, "Error: could not read all of format_new");
		m_data = NULL;
		m_size = 0;
		return;
	}
	else
	{
		csmemcpy(format_new, offset_pointer(m_data, offset), ma_header_new.format_size);
		offset += ma_header_new.format_size;
	}

	WAVEFORMATEX *wfex_new = (WAVEFORMATEX *)format_new;

	if (wfex_new->cbSize != ma_header_new.format_size - sizeof(WAVEFORMATEX))
	{
		match_vassert(THIS_FILE, 288, false, "false");
		m_data = NULL;
		m_size = 0;
		return;
	}

	if (csmemcmp(&ma_header_new, &m_header, sizeof(ma_header_new)) != 0 || csmemcmp(wfex_new, m_format, ma_header_new.format_size) != 0)
	{
		csmemcpy(&m_header, &ma_header_new, sizeof(ma_header_new));
		csmemcpy(m_format, wfex_new, ma_header_new.format_size);

		HRESULT result = initialize_decoder(&m_decoder, &m_header, m_format);

		if (FAILED(result))
		{
			match_vassert(THIS_FILE, 304, false, "false");
			m_data = NULL;
			m_size = 0;
			return;
		}
	}

	debug_print(this, "c_decompress_wma::attach: end\n");
}

void c_decompress_wma::debug_print(c_decompress_wma const *decompress_wma, char const *format, ...)
{
}

WAVEFORMATEX const *c_decompress_wma::get_format() const
{
	return m_wfex;
}

void c_decompress_wma::reset()
{
	if (!m_data)
	{
		return;
	}

	debug_print(this, "c_decompress_wma::reset: begin\n");
	m_consumed = 0;
	m_input_offset = 0;
	m_decoded = 0;
	m_needs_input = true;

	HRESULT result = m_decoder->Flush();

	if (FAILED(result))
	{
		match_vassert(THIS_FILE, 333, false, "false");
	}

	debug_print(this, "c_decompress_wma::reset: end\n");
}

unsigned long c_decompress_wma::get_data(unsigned long request, byte *buffer)
{
	debug_print(this, "c_decompress_wma::get_data(%d): begin\n", request);

	unsigned long total = 0;

	match_assert(THIS_FILE, 347, (request % m_wfex->nBlockAlign) == 0);

	for (;;)
	{
		unsigned long available = m_decoded - m_consumed;

		if (available)
		{
			available = min(available, request);
			debug_print(this, "... using %d bytes of decompressed data already available\n", available);

			byte *decoded_data = &m_decoded_data[m_consumed];

			csmemcpy(buffer, decoded_data, available);
			buffer += available;
			total += available;
			request -= available;
			m_consumed += available;
		}

		if (request == 0)
		{
			break;
		}

		match_assert(THIS_FILE, 373, m_consumed == m_decoded);
		m_consumed = 0;
		m_decoded = 0;

		if (m_needs_input)
		{
			if (m_size - sizeof(s_wma_sound_header) - m_header.format_size == m_input_offset)
			{
				break;
			}

			process_input();
		}

		if (!m_needs_input)
		{
			process_output();
		}
	}

	debug_print(this, "c_decompress_wma::get_data: returning %d bytes\n", total);

	return total;
}

void c_decompress_wma::detach()
{
	reset();
	m_data = NULL;
	m_size = 0;
}
