#ifndef __TAG_FILTER_H__
#define __TAG_FILTER_H__
#pragma once

/* ---------- headers */

#include <atlstr.h>

#include <vector>

/* ---------- types */

/* A named list of tag groups: the explorer shows only the tags of these groups. The groups are sorted. */
struct tag_filter
{
	CAtlString name;
	std::vector<unsigned long> group_tags;
};

#endif // __TAG_FILTER_H__
