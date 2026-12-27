/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_video_windows.h"

#include <atlbase.h>

/* ---------- constants */

#define THIS_FILE ".\\import_video_windows.cpp"

enum
{
	MINIMUM_SCREEN_SIZE_MULTIPLE = -5,
	MAXIMUM_SCREEN_SIZE_MULTIPLE = 32
};

/* ---------- code */

/* Nobody calls it any more. */
long scale_screen_dimension(long dimension, long multiple)
{
	long result;

	multiple = PIN(multiple, MINIMUM_SCREEN_SIZE_MULTIPLE, MAXIMUM_SCREEN_SIZE_MULTIPLE);

	if (multiple <= 0)
	{
		result = dimension / (1 << -multiple);
	}
	else
	{
		result = dimension * multiple;
	}

	return result;
}

/* the DirectShow filter that made a film of the TIFF files of a directory is gone in 2007 */
void video_from_bitmaps(char **arguments)
{
	match_assert(THIS_FILE, 505, false);
}
