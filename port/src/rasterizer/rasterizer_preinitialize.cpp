/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer_preinitialize.h"

/* ---------- constants */

/* sep27 rasterizer_determine_display_parameters, checked against Shipping. */
enum
{
	XC_VIDEO_STANDARD_NTSC_M = 1,
	XC_VIDEO_STANDARD_PAL_I = 3,
	XC_VIDEO_FLAGS_WIDESCREEN = 0x01,
	XC_VIDEO_FLAGS_HDTV_480p = 0x08,
	XC_VIDEO_FLAGS_LETTERBOX = 0x10,
	XC_VIDEO_FLAGS_PAL_60Hz = 0x40
};

/* ---------- public code */

void rasterizer_determine_display_parameters(unsigned long video_standard, unsigned long video_flags)
{
	rasterizer_globals.pal = video_standard == XC_VIDEO_STANDARD_PAL_I;
	if (rasterizer_globals.pal)
		rasterizer_globals.vblank_rate = (video_flags & XC_VIDEO_FLAGS_PAL_60Hz) ? 60 : 50;
	rasterizer_globals.widescreen = (video_flags & XC_VIDEO_FLAGS_WIDESCREEN) != 0;
	rasterizer_globals.letterbox = (video_flags & XC_VIDEO_FLAGS_LETTERBOX) != 0;
	rasterizer_globals.progressive = (video_flags & XC_VIDEO_FLAGS_HDTV_480p) != 0;
	rasterizer_globals.hdtv = rasterizer_globals.progressive;
}

bool rasterizer_preinitialize(void)
{
	/* Cold boot with the stock 4:3 display. The monitor refresh rate does
	   not select the console video standard. */
	rasterizer_determine_display_parameters(XC_VIDEO_STANDARD_NTSC_M, 0);

	bool presented;
	bool success = vulkan_preinitialize(RASTERIZER_TARGET_WIDTH, RASTERIZER_TARGET_HEIGHT, &presented);
	if (!success)
		error(_error_log, "### ERROR rasterizer_preinitialize failed");
	else if (!presented)
		error(_error_log, "### ERROR rasterizer_preinitialize did not present");

	/* sep27 returns device creation status even if Present failed. */
	return success;
}
