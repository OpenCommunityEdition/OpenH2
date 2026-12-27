/* ---------- headers */

#include "cseries/cseries.h"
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

/* ---------- globals */

static_assert(sizeof(rasterizer_device_parameters) == 12);
static_assert(__builtin_offsetof(s_rasterizer_globals, device_parameters) == 0x40);

static SDL_Window *rasterizer_window;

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

	/* Shipping returns device creation status even if Present failed.
	   The shell has not initialised the game's error service yet. */
	bool presented;
	return vulkan_preinitialize(RASTERIZER_TARGET_WIDTH, RASTERIZER_TARGET_HEIGHT, &presented);
}

void rasterizer_initialize(void)
{
	if (rasterizer_window)
		return;

	rasterizer_globals_initialize();
	if (rasterizer_globals.hdtv && rasterizer_globals.progressive)
		rasterizer_globals_set_bounds(32, 24, 1.0f);
	else
		rasterizer_globals_set_bounds(48, 36, 1.0f);

	/* Shipping copies the device parameters from the start of the debug options. */
	rasterizer_device_parameters &parameters = rasterizer_globals.device_parameters;
	csmemcpy(&parameters, &rasterizer_debug_options, sizeof(parameters));
	if (parameters.vblank_interval < 0 || parameters.vblank_interval > 2)
		parameters.vblank_interval = 1;

	rectangle2d const &bounds = rasterizer_globals.screen_bounds;
	rasterizer_window = vulkan_window_new(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0,
		parameters.vblank_interval == 0, false);
}

bool rasterizer_is_initialized(void)
{
	/* Shipping tests the device here. The separate initialized flag also
	   requires the render targets, shaders and caches. */
	return rasterizer_window != NULL;
}

void rasterizer_dispose(void)
{
	if (rasterizer_window)
	{
		vulkan_window_delete(rasterizer_window);
		rasterizer_window = NULL;
	}
}
