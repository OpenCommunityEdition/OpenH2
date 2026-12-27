/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/import_font.h"
#include "cseries/cseries_errors.h"

/* ---------- code */

bool import_myth_font(file_reference *file, void *user_data)
{
	error(_error_silent, "### ERROR new style font tag doesn't support old myth style fonts");

	return false;
}
