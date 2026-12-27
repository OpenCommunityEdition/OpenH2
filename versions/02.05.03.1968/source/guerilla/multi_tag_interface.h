#ifndef __MULTI_TAG_INTERFACE_H__
#define __MULTI_TAG_INTERFACE_H__
#pragma once

/* ---------- headers */

#include <afxtempl.h>

/* ---------- types */

struct tag_group;

class tag_information;

/* writes several tags of one group beside each other into a text file */
class multi_tag_interface
{
public:
	void add_tag(tag_information* tag)
	{
		tags.Add(tag);
	}

	int export(const char* path);

private:
	CArray<tag_information*, tag_information*> tags;
	const tag_group* group;
};

#endif // __MULTI_TAG_INTERFACE_H__
