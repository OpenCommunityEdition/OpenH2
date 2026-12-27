/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/xsync.h"
#include "tag_files/tag_files_xbox.h"

/* ---------- code */

void xsync(char **arguments)
{
	tag_files_xbox_synchronize_xbox_with_pc(0);
}

void xsync_clean(char **arguments)
{
	tag_files_xbox_synchronize_xbox_with_pc(FLAG(_tag_files_xbox_synchronize_clean_bit));
}

void xsync_robust(char **arguments)
{
	tag_files_xbox_synchronize_xbox_with_pc(FLAG(_tag_files_xbox_synchronize_robust_bit));
}

void xsync_misc(char **arguments)
{
	tag_files_xbox_synchronize_xbox_with_pc(FLAG(_tag_files_xbox_synchronize_misc_bit));
}
