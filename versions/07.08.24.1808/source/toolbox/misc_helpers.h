#ifndef __MISC_HELPERS_H__
#define __MISC_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- classes */

#ifdef TAG_BUILD
/* Sets a flag for as long as it exists, unless somebody else has set it already. */
class c_reentrancy_guard
{
public:
	c_reentrancy_guard(bool *cookie) :
		m_cookie(cookie)
	{
		match_assert("e:\\h2v\\main\\source\\toolbox\\misc_helpers.h", 24, cookie);
		m_already_entered = *cookie;
		if (!m_already_entered)
		{
			*m_cookie = true;
		}
	}

	~c_reentrancy_guard()
	{
		if (!m_already_entered)
		{
			*m_cookie = m_already_entered;
		}
	}

	bool already_entered(void) const
	{
		return m_already_entered;
	}

	bool entered(void) const
	{
		return !m_already_entered;
	}

private:
	bool *m_cookie;
	bool m_already_entered;
};
#endif

/* ---------- prototypes */

char const *path_add_parent_directory(char const *original_path, char const *stripped_path);

#ifndef _XBOX
bool string_to_color(wchar_t const *string, union real_argb_color *out_color);

/* the names of these are not known */
void xbox_reboot_cold(void);
void xbox_reboot_warm(void);
void xbox_reboot_to_tag_build(void);
void xbox_reboot_to_cache_build(void);
#endif

#endif // __MISC_HELPERS_H__
