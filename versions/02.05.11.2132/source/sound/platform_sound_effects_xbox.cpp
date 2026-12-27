/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_dsound.h"

/* ---------- public code */

bool platform_sound_xbox_build_mixbins(bool surround_enabled, long output_effect, long channel_type, real gain, _DSMIXBINVOLUMEPAIR *mixbins, long *in_out_mixbin_count)
{
	static profile_section profile_section_platform_sound_build_mixbins = { "platform_sound_build_mixbins", NONE, true };

	bool result = false;
	long maximum_mixbin_count = *in_out_mixbin_count;

	*in_out_mixbin_count = 0;

	profile_enter(profile_section_platform_sound_build_mixbins);

	switch (output_effect)
	{
		case _platform_sound_output_effect_none:
		{
			result = true;
			*in_out_mixbin_count = 0;
			break;
		}
		case _platform_sound_output_front_speakers:
		{
			if (maximum_mixbin_count >= 2)
			{
				mixbins[0].dwMixBin = DSMIXBIN_FRONT_LEFT;
				mixbins[0].lVolume = dsound_volume_from_gain(gain, 0);
				mixbins[1].dwMixBin = DSMIXBIN_FRONT_RIGHT;
				mixbins[1].lVolume = dsound_volume_from_gain(gain, 0);
				result = true;
				*in_out_mixbin_count += 2;
			}

			break;
		}
		case _platform_sound_output_rear_speakers:
		{
			if (maximum_mixbin_count >= 2)
			{
				if (surround_enabled)
				{
					mixbins[0].dwMixBin = DSMIXBIN_BACK_LEFT;
					mixbins[0].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins[1].dwMixBin = DSMIXBIN_BACK_RIGHT;
					mixbins[1].lVolume = dsound_volume_from_gain(gain, 0);
				}
				else
				{
					mixbins[0].dwMixBin = DSMIXBIN_FRONT_LEFT;
					mixbins[0].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins[1].dwMixBin = DSMIXBIN_FRONT_RIGHT;
					mixbins[1].lVolume = dsound_volume_from_gain(gain, 0);
				}

				result = true;
				*in_out_mixbin_count += 2;
			}

			break;
		}
		case _platform_sound_output_center_speakers:
		{
			if (surround_enabled)
			{
				if (maximum_mixbin_count >= 2)
				{
					mixbins[0].dwMixBin = DSMIXBIN_FRONT_CENTER;
					mixbins[0].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins[1].dwMixBin = DSMIXBIN_LOW_FREQUENCY;
					mixbins[1].lVolume = dsound_volume_from_gain(gain, 0);
					result = true;
					*in_out_mixbin_count += 2;
				}
			}
			else
			{
				if (maximum_mixbin_count >= 4)
				{
					mixbins[0].dwMixBin = DSMIXBIN_FRONT_LEFT;
					mixbins[0].lVolume = dsound_volume_from_gain(gain * 0.5f, 0);
					mixbins[1].dwMixBin = DSMIXBIN_FRONT_LEFT;
					mixbins[1].lVolume = dsound_volume_from_gain(0.0f, 0);
					mixbins[2].dwMixBin = DSMIXBIN_FRONT_RIGHT;
					mixbins[2].lVolume = dsound_volume_from_gain(gain * 0.5f, 0);
					mixbins[3].dwMixBin = DSMIXBIN_FRONT_RIGHT;
					mixbins[3].lVolume = dsound_volume_from_gain(0.0f, 0);
				}
			}

			break;
		}
	}

	profile_exit(profile_section_platform_sound_build_mixbins);

	return result;
}
