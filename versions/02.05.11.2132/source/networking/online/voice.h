#ifndef __VOICE_H__
#define __VOICE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_voice_processing_mode
{
	_voice_processing_mode_inactive = 0,
	_voice_processing_mode_loopback,
	_voice_processing_mode_voicechat,
	_voice_processing_mode_speech_recognition,

	k_number_of_voice_processing_modes
};

/* ---------- prototypes */

void voice_initialize(void);
void voice_dispose(void);

#endif // __VOICE_H__
