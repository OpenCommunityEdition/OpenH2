/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"
#include "tool/tool.h"

/* ---------- prototypes */

static bool import_unicode_hud_text_file(file_reference *file, void *user_data);

/* ---------- globals */

static import_definition import_unicode_hud_text_definitions[] =
{
	{ "hmt", import_unicode_hud_text_file, NULL, NULL }
};

/* ---------- code */

/* tool.exe has nothing of this file but the texts "hmt" and "%s%s%s": the names are inferred, the code is not known */
static bool import_unicode_hud_text_file(file_reference *file, void *user_data)
{
	return false;
}
