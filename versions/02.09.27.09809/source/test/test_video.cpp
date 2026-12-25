/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "rasterizer/rasterizer_globals.h"
#include "test/test_video.h"

/* ---------- constants */

enum e_display_standard
{
	_display_standard_ntsc = 0,
	_display_standard_pal50,
	_display_standard_pal60,
	k_display_standard_count
};

/* ---------- globals */

char *k_display_standard_description[k_display_standard_count] =
{
	"NTSC",
	"PAL50",
	"PAL60"
};

/* ---------- public code */

void test_display_video_standard(void)
{
	long display_standard = _display_standard_ntsc;

	if (rasterizer_get_is_pal())
	{
		display_standard = rasterizer_get_vblank_rate() == 50 ? _display_standard_pal50 : _display_standard_pal60;
	}

	console_printf(k_display_standard_description[display_standard]);
}
