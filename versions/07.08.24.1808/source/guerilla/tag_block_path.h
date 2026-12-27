#ifndef __TAG_BLOCK_PATH_H__
#define __TAG_BLOCK_PATH_H__
#pragma once

/* ---------- headers */

#include <vector>

/* ---------- constants */

/* chooses the constructor that makes the path of the parent */
enum dummy_block_path_param
{
	_dummy_block_path_param
};

/* ---------- types */

class block_information;
struct tag_block;

/* the way from a tag to one of its blocks: the blocks passed and the index of the element taken in each but the last */
class tag_block_path
{
public:
	tag_block_path(long tag_index, block_information* block_info);
	tag_block_path(const tag_block_path& parent_path, long block_index, block_information* block_info);
	tag_block_path(const tag_block_path& child_path, dummy_block_path_param dummy);

	tag_block* get_block() const;
	block_information* get_block_info() const;
	long get_tag_index() const;
	bool has_parent_block() const;
	bool operator==(const tag_block_path& other) const;

private:
	std::vector<block_information*> block_info_path;
	std::vector<long> block_indices;
	long tag_index;
};

#endif // __TAG_BLOCK_PATH_H__
