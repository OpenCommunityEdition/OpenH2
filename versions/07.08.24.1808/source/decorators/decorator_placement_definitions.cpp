/* In 2007 this block has an object of its own (between render_prt.obj and decorator_visibility.obj in tool). Nothing in the programs shows the
name of the file: this one is a guess. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_definitions.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_kilo = 1024
};

/* ---------- globals */

GLOBAL_TAG_BLOCK(decorator_placement_block, 32*k_kilo, sizeof(s_decorator_placement), NULL, NULL, NULL)
{
	{ _field_long_integer, "internal data 1" },
	{ _field_long_integer, "compressed position" },
	{ _field_rgb_color, "tint color" },
	{ _field_rgb_color, "lightmap color" },
	{ _field_long_integer, "compressed light direction" },
	{ _field_long_integer, "compressed light 2 direction" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD
