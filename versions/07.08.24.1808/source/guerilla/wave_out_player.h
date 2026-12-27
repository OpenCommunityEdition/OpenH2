#ifndef __WAVE_OUT_PLAYER_H__
#define __WAVE_OUT_PLAYER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_definitions.h"

#include <mmreg.h>
#include <mmsystem.h>
#include <msacm.h>

/* ---------- constants */

#ifndef WAVE_FORMAT_XBOX_ADPCM
#define WAVE_FORMAT_XBOX_ADPCM 0x0069
#endif

/* ---------- types */

/* Plays the samples of a sound with the wave functions of Windows. */
class c_wave_out_player
{
public:
	c_wave_out_player() :
		m_wave_out(NULL),
		m_encoding(NONE),
		m_compression(NONE)
	{
		HMODULE adpcm_module = LoadLibraryA("bin\\xbadpcm.acm");

		if (adpcm_module)
		{
			FARPROC driver_proc = GetProcAddress(adpcm_module, "DriverProc");

			if (driver_proc)
			{
				HACMDRIVERID driver_id = NULL;

				MMRESULT result = acmDriverAdd(&driver_id, adpcm_module, reinterpret_cast<LPARAM>(driver_proc), 0, ACM_DRIVERADDF_FUNCTION);
			}
		}
	}

	~c_wave_out_player()
	{
		waveOutReset(m_wave_out);
		waveOutUnprepareHeader(m_wave_out, &m_header, 4); // the original gives the size of a pointer
		waveOutClose(m_wave_out);
		m_wave_out = NULL;
	}

	bool is_playing() const
	{
		return m_wave_out && !(m_header.dwFlags & WHDR_DONE);
	}

	void stop()
	{
		if (m_wave_out)
		{
			waveOutReset(m_wave_out);
		}
	}

	void play(void* samples, long size, long sample_rate, long encoding, long compression)
	{
		if ((encoding == m_encoding && compression == m_compression) || open(sample_rate, encoding, compression))
		{
			if (waveOutUnprepareHeader(m_wave_out, &m_header, sizeof(m_header)) == WAVERR_STILLPLAYING)
			{
				return;
			}
			else
			{
				csmemset(&m_header, 0, sizeof(m_header));
				m_header.lpData = static_cast<char*>(samples);
				m_header.dwBufferLength = size;
				m_header.dwFlags = 0;
				m_header.dwLoops = 0;
				waveOutPrepareHeader(m_wave_out, &m_header, sizeof(m_header));
				waveOutWrite(m_wave_out, &m_header, sizeof(m_header));
			}
		}
	}

private:
	static BOOL CALLBACK format_enum_callback(HACMDRIVERID driver_id, LPACMFORMATDETAILS details, DWORD instance, DWORD support)
	{
		return FALSE;
	}

	bool open(long sample_rate, long encoding, long compression)
	{
		bool success = false;

		m_encoding = NONE;
		m_compression = NONE;

		if (m_wave_out)
		{
			waveOutReset(m_wave_out);
			waveOutClose(m_wave_out);
			m_wave_out = NULL;
		}

		MMRESULT unused_result = MMSYSERR_NOERROR; // set, never read
		MMRESULT result;
		WAVEFORMATEX uncompressed_format;
		struct
		{
			WAVEFORMATEX format;
			BYTE extra_data[32];
		} compressed_format_storage;
		WAVEFORMATEX* format = &compressed_format_storage.format;

		uncompressed_format.wFormatTag = WAVE_FORMAT_PCM;
		uncompressed_format.wBitsPerSample = 16;
		uncompressed_format.nChannels = encoding == _sound_encoding_stereo ? 2 : 1;
		uncompressed_format.nBlockAlign = uncompressed_format.wBitsPerSample / 8 * uncompressed_format.nChannels;
		uncompressed_format.nSamplesPerSec = sound_samples_per_second(sample_rate);
		uncompressed_format.nAvgBytesPerSec = uncompressed_format.nBlockAlign * uncompressed_format.nSamplesPerSec;
		uncompressed_format.cbSize = 0;

		if (format)
		{
			ACMFORMATDETAILS format_details;

			*format = uncompressed_format;
			csmemset(&format_details, 0, sizeof(format_details));
			format_details.cbStruct = sizeof(format_details);
			format_details.dwFormatIndex = 1;
			format_details.dwFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			format_details.pwfx = format;
			format_details.cbwfx = sizeof(compressed_format_storage);
			format->wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			format->cbSize = sizeof(compressed_format_storage.extra_data);

			result = acmFormatEnum(NULL, &format_details, format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC);
			if (result != MMSYSERR_NOERROR)
			{
				match_vwarn("e:\\h2v\\main\\source\\h2guerilla\\wave_out_player.h", 157, false, "acmFormatEnum failed!");
			}
		}

		switch (compression)
		{
		case _sound_compression_none_le:
			format = &uncompressed_format;
			break;
		case _sound_compression_xbox_adpcm:
		case _sound_compression_ima_adpcm:
			format = &compressed_format_storage.format;
			break;
		}

		if (format)
		{
			if (waveOutOpen(&m_wave_out, WAVE_MAPPER, format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)
			{
				m_encoding = encoding;
				m_compression = compression;
				success = true;
			}
		}

		return success;
	}

	WAVEHDR m_header;
	HWAVEOUT m_wave_out;
	long m_encoding;
	long m_compression;
};

#endif // __WAVE_OUT_PLAYER_H__
