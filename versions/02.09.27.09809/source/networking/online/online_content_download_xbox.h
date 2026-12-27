#ifndef __ONLINE_CONTENT_DOWNLOAD_XBOX_H__
#define __ONLINE_CONTENT_DOWNLOAD_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- forward declarations */

struct s_downloaded_content_find;

/* ---------- types */

struct s_downloaded_content
{
	c_static_string<260> content_dir;
	c_static_wchar_string<128> display_name;
};

/* ---------- prototypes */

bool downloaded_content_find_first(s_downloaded_content_find **find_handle, s_downloaded_content *content);
bool downloaded_content_find_next(s_downloaded_content_find *find_handle, s_downloaded_content *content);
#ifdef _XBOX
bool online_content_search_new_content_is_available(void);
#else
inline bool online_content_search_new_content_is_available(void)
{
	return false;
}
#endif
long online_content_search_for_new_content(void);
void online_content_search_notify_new_content_results(long result);

#endif // __ONLINE_CONTENT_DOWNLOAD_XBOX_H__
