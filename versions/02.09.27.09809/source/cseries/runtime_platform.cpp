/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_platform.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#endif

#ifdef TAG_BUILD
/* ---------- operators */

inline ENUM_PREFIX_INCREMENT(e_language)
#endif

/* ---------- globals */

#ifdef _XBOX
e_runtime_platform_type active_type = _runtime_platform_xbox;
#else
e_runtime_platform_type active_type = _runtime_platform_not_xbox;
#endif
#ifdef TAG_BUILD
static bool g_building_for_cache_file = false;
static e_language g_runtime_language = _language_english;
#endif

/* ---------- public code */

e_runtime_platform_type get_runtime_platform_type(void)
{
	return active_type;
}

e_runtime_platform_type set_runtime_platform_type(e_runtime_platform_type new_type)
{
	e_runtime_platform_type old_type = active_type;

	active_type = new_type;

	return old_type;
}

#ifdef TAG_BUILD

/* the language that the tags are loaded and built for */
e_language runtime_platform_get_language(void)
{
	return g_runtime_language;
}

e_language runtime_platform_set_language(e_language new_language)
{
	e_language old_language = g_runtime_language;

	g_runtime_language = new_language;

	return old_language;
}

bool runtime_platform_building_for_cache_file(void)
{
	return g_building_for_cache_file;
}

void runtime_platform_set_building_for_cache_file(bool building_for_cache_file)
{
	g_building_for_cache_file = building_for_cache_file;
}

bool runtime_platform_set_language_by_name(char const *language_name)
{
	bool success = false;

	for (e_language language = k_first_language; language < k_language_count; ++language)
	{
		if (stricmp(language_name, get_language_display_name(language)) == 0)
		{
			g_runtime_language = language;
			success = true;
		}
	}

	return success;
}

void runtime_platform_select_language(char const *language_name)
{
	if (!runtime_platform_set_language_by_name(language_name))
	{
		error(_error_silent, "language '%s' is not supported", language_name);
	}
}

#endif
