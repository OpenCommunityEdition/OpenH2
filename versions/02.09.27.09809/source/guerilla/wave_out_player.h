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
		HMODULE adpcm_module = LoadLibrary("bin\\xbadpcm.acm");

		if (adpcm_module)
		{
			FARPROC driver_proc = GetProcAddress(adpcm_module, "DriverProc");

			if (driver_proc)
			{
				HACMDRIVERID driver_id = NULL;

				acmDriverAdd(&driver_id, adpcm_module, reinterpret_cast<LPARAM>(driver_proc), 0, ACM_DRIVERADDF_FUNCTION);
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
		if ((encoding == m_encoding && compression == m_compression) || open((short)sample_rate, encoding, compression))
		{
			if (waveOutUnprepareHeader(m_wave_out, &m_header, sizeof(m_header)) != WAVERR_STILLPLAYING)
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

	bool open(short sample_rate, long encoding, long compression)
	{
		WAVEFORMATEX uncompressed_format;
		struct
		{
			WAVEFORMATEX format;
			BYTE extra_data[32];
		} compressed_format_storage;
		bool success = false;

		m_encoding = NONE;
		m_compression = NONE;

		if (m_wave_out)
		{
			waveOutReset(m_wave_out);
			waveOutClose(m_wave_out);
			m_wave_out = NULL;
		}

		WAVEFORMATEX* format = &compressed_format_storage.format;

		uncompressed_format.wFormatTag = WAVE_FORMAT_PCM;
		uncompressed_format.wBitsPerSample = 16;
		uncompressed_format.nChannels = encoding == _sound_encoding_stereo ? 2 : 1;
		uncompressed_format.nBlockAlign = uncompressed_format.nChannels * 2;
		uncompressed_format.nSamplesPerSec = sound_samples_per_second(sample_rate);
		uncompressed_format.nAvgBytesPerSec = uncompressed_format.nBlockAlign * uncompressed_format.nSamplesPerSec;
		uncompressed_format.cbSize = 0;

		compressed_format_storage.format = uncompressed_format;

		{
			ACMFORMATDETAILS format_details;

			csmemset(&format_details, 0, sizeof(format_details));
			format_details.cbStruct = sizeof(format_details);
			format_details.dwFormatIndex = 1;
			format_details.dwFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			format_details.pwfx = &compressed_format_storage.format;
			format_details.cbwfx = sizeof(compressed_format_storage.format) + sizeof(compressed_format_storage.extra_data);
			compressed_format_storage.format.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			compressed_format_storage.format.cbSize = sizeof(compressed_format_storage.extra_data);

			match_vwarn("..\\..\\source\\guerilla\\wave_out_player.h", 157, acmFormatEnum(NULL, &format_details, format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC) == MMSYSERR_NOERROR, "acmFormatEnum failed!");
		}

		switch (compression)
		{
		case _sound_compression_xbox_adpcm:
		case _sound_compression_ima_adpcm:
			format = &compressed_format_storage.format;
			break;
		case _sound_compression_none_le:
			format = &uncompressed_format;
			break;
		}

		if (waveOutOpen(&m_wave_out, WAVE_MAPPER, format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)
		{
			m_compression = compression;
			m_encoding = encoding;
			success = true;
		}

		return success;
	}

	WAVEHDR m_header;
	HWAVEOUT m_wave_out;
	long m_encoding;
	long m_compression;
};

#endif // __WAVE_OUT_PLAYER_H__
