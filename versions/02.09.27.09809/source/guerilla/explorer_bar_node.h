#ifndef __EXPLORER_BAR_NODE_H__
#define __EXPLORER_BAR_NODE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "source_control/source_control.h"

#include <atlstr.h>

#include <boost/shared_ptr.hpp>

#include <deque>

/* ---------- constants */

#define EXPLORER_BAR_NODE_H "..\\..\\source\\guerilla\\explorer_bar_node.h"

enum
{
	_folder_image_open_bit = 0,
	_folder_image_source_control_bit,

	_tag_image = 4,
	_tag_image_checked_out_by_others,
	_tag_image_checked_out,
	_tag_image_not_in_source_control,
	_tag_image_checked_out_not_in_source_control
};

/* ---------- types */

typedef BOOL (WINAPI* read_directory_changes_function)(HANDLE directory, LPVOID buffer, DWORD buffer_length, BOOL watch_subtree, DWORD notify_filter, LPDWORD bytes_returned, LPOVERLAPPED overlapped, LPOVERLAPPED_COMPLETION_ROUTINE completion_routine);

struct node_base
{
	node_base(CTreeCtrl* tree) :
		tree(tree),
		flags(NONE)
	{
	}

	void set_flags(unsigned long new_flags);

	CAtlString name;
	CTreeCtrl* tree;
	HTREEITEM tree_item;
	long name_index;
	unsigned long flags;
};

struct node_file : public node_base
{
	node_file(CTreeCtrl* tree, unsigned long group_tag) :
		node_base(tree),
		group_tag(group_tag)
	{
	}

	unsigned long group_tag;
};

struct node_directory : public node_base
{
	node_directory(CTreeCtrl* tree) :
		node_base(tree),
		change_directory(INVALID_HANDLE_VALUE)
	{
	}

	~node_directory()
	{
		CancelIo(change_directory);
	}

	void watch_changes(read_directory_changes_function read_directory_changes)
	{
		if (change_directory != INVALID_HANDLE_VALUE)
		{
			csmemset(&change_overlapped, 0, sizeof(change_overlapped));

			if (!read_directory_changes(change_directory, NULL, 0, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME, NULL, &change_overlapped, NULL))
			{
				match_vwarn(EXPLORER_BAR_NODE_H, 180, false, "blah");
			}
		}
	}

	std::deque<node_file> files;
	std::deque<boost::shared_ptr<node_directory> > directories;
	HANDLE change_directory;
	OVERLAPPED change_overlapped;
};

#endif // __EXPLORER_BAR_NODE_H__
