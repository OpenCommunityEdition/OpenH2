/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/data_dialog.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "guerilla/tag_information.h"
#include "guerilla/tolerant_data_exchange.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"

#include <mmreg.h>
#include <mmsystem.h>
#include <msacm.h>

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "data_dialog.cpp"

#ifndef WAVE_FORMAT_XBOX_ADPCM
#define WAVE_FORMAT_XBOX_ADPCM 0x0069
#endif

/* ---------- types */

struct xbox_adpcm_wave_format
{
	long unknown_00; // never used: a guess from the four bytes before the format on the stack
	WAVEFORMATEX format;
	BYTE extra_data[32];
};

/* ---------- prototypes */

void WriteWaveData(sound_definition* sound, sound_permutation* permutation, HWND callback_window);

/* ---------- globals */

HANDLE hWaveHdr = NULL;
HWAVEOUT hWaveOut = NULL;
HWND last_callback_window = NULL;
DWORD last_encoding = NONE;

/* ---------- message map */

IMPLEMENT_DYNCREATE(data_dialog, field_dialog_named)

BEGIN_MESSAGE_MAP(data_dialog, field_dialog)
	ON_EN_CHANGE(IDC_DATA_TEXT, SetModifiedFlag)
	ON_BN_CLICKED(IDC_DATA_PLAY, OnPlay)
	ON_BN_CLICKED(IDC_DATA_STOP, OnStop)
END_MESSAGE_MAP()

/* ---------- code */

data_dialog::data_dialog() :
	m_is_text(true),
	m_text(NULL)
{
}

data_dialog::~data_dialog()
{
	OnStop();

	if (m_text)
	{
		match_free(THIS_FILE, 40, m_text);
	}
}

int data_dialog::create(CWnd* parent, field_information* field)
{
	int result = field_dialog_named::create(parent, data_dialog::IDD, field, _field_data);

	if (result && field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		GetDlgItem(IDC_DATA_PLAY)->ShowWindow(SW_SHOW);
		GetDlgItem(IDC_DATA_STOP)->ShowWindow(SW_SHOW);
	}

	return result;
}

void data_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	field_dialog_named::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_DATA_SIZE, m_size_edit);

	m_is_text = TEST_FLAG(static_cast<tag_data_definition const*>(field_info->field->definition)->flags, _tag_data_is_text_bit);
	if (m_is_text)
	{
		DDX_Control(data_exchange, IDC_DATA_TEXT, m_text_edit);

		if (!m_text)
		{
			CFont* font = new CFont;

			font->CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, FF_MODERN | MONO_FONT, "");
			m_text_edit.SetFont(font);

			long maximum_size = static_cast<tag_data_definition const*>(field_info->field->definition)->maximum_size;

			m_text = static_cast<char*>(match_malloc(THIS_FILE, 82, maximum_size));
			m_text_edit.SetLimitText(maximum_size - 1);
		}
	}

	CheckEnablement(data_exchange);

	if (field_info->address)
	{
		if (m_is_text)
		{
			CEdit* edit = static_cast<CEdit*>(GetDlgItem(IDC_DATA_TEXT));

			edit->EnableWindow(TRUE);
			edit->SetReadOnly(!can_be_modified());

			if (!data_exchange->m_bSaveAndValidate && m_text)
			{
				tag_data* data = static_cast<tag_data*>(field_info->address);

				if (data->size)
				{
					lstrcpyn(m_text, static_cast<char*>(data->address), data->size);
					m_text[MIN(static_cast<tag_data*>(field_info->address)->size, static_cast<tag_data_definition const*>(field_info->field->definition)->maximum_size - 1)] = 0;
				}
				else
				{
					m_text[0] = 0;
				}
			}

			DDX_Text(data_exchange, IDC_DATA_TEXT, m_text, static_cast<tag_data*>(field_info->address)->definition->maximum_size);

			if (data_exchange->m_bSaveAndValidate && can_be_modified())
			{
				long size = lstrlen(m_text) + 1;

				if (tag_data_resize(static_cast<tag_data*>(field_info->address), size))
				{
					lstrcpy(static_cast<char*>(static_cast<tag_data*>(field_info->address)->address), m_text);
				}
				else
				{
					error(_error_immediate, "error: couldn't resize tag data");
				}
			}
		}

		long size = static_cast<tag_data*>(field_info->address)->size;
		BOOL save_and_validate = data_exchange->m_bSaveAndValidate;

		data_exchange->m_bSaveAndValidate = FALSE;
		TolerantDDX_Text(data_exchange, IDC_DATA_SIZE, size);
		data_exchange->m_bSaveAndValidate = save_and_validate;
	}
}

BOOL data_dialog::OnInitDialog()
{
	field_dialog_named::OnInitDialog();

	if (!m_is_text)
	{
		CRect dialog_bounds;
		CRect size_bounds;

		GetWindowRect(&dialog_bounds);
		m_size_edit.GetWindowRect(&size_bounds);

		CSize edit_size = size_bounds.Size();
		CSize dialog_size = dialog_bounds.Size();
		short border = 2 * (size_bounds.top - dialog_bounds.top);

		SetWindowPos(NULL, 0, 0, dialog_size.cx, edit_size.cy + border, SWP_NOMOVE | SWP_NOZORDER | SWP_SHOWWINDOW);
		m_text_edit.DestroyWindow();
	}

	return TRUE;
}

inline BOOL CALLBACK format_enum_callback(HACMDRIVERID driver_id, LPACMFORMATDETAILS details, DWORD instance, DWORD support)
{
	return FALSE;
}

void WriteWaveData(sound_definition* sound, sound_permutation* permutation, HWND callback_window)
{
	static WAVEHDR wave_header;
	static HMODULE adpcm_module = NULL;
	bool reopened = false;

	if (last_encoding != MAKELONG(sound->encoding, sound->compression) || !hWaveOut || last_callback_window != callback_window)
	{
		if (hWaveOut)
		{
			waveOutReset(hWaveOut);
			waveOutClose(hWaveOut);
			reopened = true;
		}

		if (!adpcm_module)
		{
			char path[MAX_PATH];

			adpcm_module = LoadLibrary("bin\\xbadpcm.acm");
			GetModuleFileName(adpcm_module, path, MAX_PATH);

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

		WAVEFORMATEX pcm_format;
		xbox_adpcm_wave_format adpcm_format;
		WAVEFORMATEX* format = &adpcm_format.format;

		pcm_format.wFormatTag = WAVE_FORMAT_PCM;
		pcm_format.wBitsPerSample = 16;
		pcm_format.nChannels = sound->encoding == _sound_encoding_stereo ? 2 : 1;
		pcm_format.nBlockAlign = pcm_format.nChannels * 2;
		pcm_format.nSamplesPerSec = sound_samples_per_second(sound->sample_rate);
		pcm_format.nAvgBytesPerSec = pcm_format.nBlockAlign * pcm_format.nSamplesPerSec;
		pcm_format.cbSize = 0;

		adpcm_format.format = pcm_format;

		{
			ACMFORMATDETAILS details;

			csmemset(&details, 0, sizeof(details));
			details.cbStruct = sizeof(details);
			details.dwFormatIndex = 1;
			details.dwFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			details.pwfx = &adpcm_format.format;
			details.cbwfx = sizeof(adpcm_format.format) + sizeof(adpcm_format.extra_data);
			adpcm_format.format.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
			adpcm_format.format.cbSize = sizeof(adpcm_format.extra_data);

			match_vwarn(THIS_FILE, 294, acmFormatEnum(NULL, &details, format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC) == MMSYSERR_NOERROR, "acmFormatEnum failed!");
		}

		switch (sound->compression)
		{
		case _sound_compression_xbox_adpcm:
		case _sound_compression_ima_adpcm:
			format = &adpcm_format.format;
			break;
		case _sound_compression_none_little_endian:
			format = &pcm_format;
			break;
		}

		if (waveOutOpen(&hWaveOut, WAVE_MAPPER, format, reinterpret_cast<DWORD>(callback_window), 0, callback_window ? CALLBACK_WINDOW : CALLBACK_NULL) != MMSYSERR_NOERROR)
		{
			MessageBox(NULL, "Failed to open waveform output device.", NULL, MB_OK | MB_ICONEXCLAMATION);
			return;
		}

		last_encoding = MAKELONG(sound->encoding, sound->compression);
		last_callback_window = callback_window;
	}

	if (!hWaveHdr)
	{
		hWaveHdr = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, sizeof(WAVEHDR));

		if (!hWaveHdr)
		{
			MessageBox(NULL, "Not enough memory for header.", NULL, MB_OK | MB_ICONEXCLAMATION);
			return;
		}
	}

	if (!reopened || waveOutUnprepareHeader(hWaveOut, &wave_header, sizeof(wave_header)) != WAVERR_STILLPLAYING)
	{
		csmemset(&wave_header, 0, sizeof(wave_header));
		wave_header.lpData = static_cast<char*>(tag_data_get_pointer(&permutation->samples, 0, permutation->samples.size));
		wave_header.dwBufferLength = permutation->samples.size;
		wave_header.dwFlags = 0;
		wave_header.dwLoops = 0;
		waveOutPrepareHeader(hWaveOut, &wave_header, sizeof(wave_header));
		waveOutWrite(hWaveOut, &wave_header, sizeof(wave_header));
	}
}

void data_dialog::OnPlay()
{
	if (field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		block_information* permutation_block = field_info->get_parent_field();
		long permutation_index = permutation_block->get_element();
		sound_permutation* permutation = TAG_BLOCK_GET_ELEMENT(permutation_block->get_block(), permutation_index, sound_permutation);

		WriteWaveData(static_cast<sound_definition*>(field_info->tag_info->get_first_field()->address), permutation, NULL);
	}
}

void data_dialog::OnStop()
{
	if (field_info->tag_info->get_group_tag() == SOUND_DEFINITION_TAG)
	{
		waveOutReset(hWaveOut);
	}
}
