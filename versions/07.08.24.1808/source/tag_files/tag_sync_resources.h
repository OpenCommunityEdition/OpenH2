#ifndef __TAG_SYNC_RESOURCES_H__
#define __TAG_SYNC_RESOURCES_H__
#pragma once

/* ---------- classes */

/* Takes the resources of the tags that are sent to the game. Only its calls are known: the names are guesses. */
class c_tag_sync_resources
{
public:
	virtual long round_up_read_size(long offset) = 0;
	virtual void *get_scratch_space(long size, long *actual_size) = 0;
	virtual bool add_resource(long type, void const *data, long size, long *offset) = 0;
};

#endif // __TAG_SYNC_RESOURCES_H__
