#pragma once

struct tag_block
{
	long count;
	long offset_from_base_address;
};

struct tag_data
{
	long size;
	long offset_from_base_address;
};

struct tag_reference
{
	unsigned long group_tag;
	long index;
};
