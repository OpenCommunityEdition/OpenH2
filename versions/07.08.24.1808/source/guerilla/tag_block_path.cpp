/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"
#include "guerilla/tag_information.h"
#include "guerilla/tag_block_path.h"

/* ---------- constants */

#define THIS_FILE ".\\tag_block_path.cpp"

/* ---------- code */

tag_block_path::tag_block_path(long tag_index, block_information* block_info) :
	tag_index(tag_index)
{
	block_info_path.push_back(block_info);
}

tag_block_path::tag_block_path(const tag_block_path& parent_path, long block_index, block_information* block_info) :
	block_info_path(parent_path.block_info_path.size() + 1),
	block_indices(parent_path.block_indices.size() + 1),
	tag_index(parent_path.tag_index)
{
	match_assert(THIS_FILE, 25, block_info_path.size()>=1);
	match_assert(THIS_FILE, 26, block_info_path.size()==block_indices.size()+1);
	std::copy(parent_path.block_info_path.begin(), parent_path.block_info_path.end(), block_info_path.begin());
	std::copy(parent_path.block_indices.begin(), parent_path.block_indices.end(), block_indices.begin());
	block_info_path.back() = block_info;
	block_indices.back() = block_index;
}

tag_block_path::tag_block_path(const tag_block_path& child_path, dummy_block_path_param dummy) :
	block_info_path(child_path.block_info_path.size() - 1),
	block_indices(child_path.block_indices.size() - 1),
	tag_index(child_path.tag_index)
{
	match_assert(THIS_FILE, 42, child_path.has_parent_block());
	std::copy(child_path.block_info_path.begin(), child_path.block_info_path.end() - 1, block_info_path.begin());
	std::copy(child_path.block_indices.begin(), child_path.block_indices.end() - 1, block_indices.begin());
}

tag_block* tag_block_path::get_block() const
{
	void* element = tag_get(NONE, tag_index);
	tag_block* block = NULL;
	long i;
	long block_count;

	match_assert(THIS_FILE, 58, block_info_path.size()>=1);
	match_assert(THIS_FILE, 59, block_info_path.size()==block_indices.size()+1);

	block_count = block_info_path.size() - 1;
	for (i = 0; i < block_count && element; ++i)
	{
		block = (tag_block*)block_info_path[i]->fixup_address(element, _field_address_type_5);
		long block_index = block_indices[i];

		element = block && block_index < block->count ? tag_block_get_element(block, block_index) : NULL;
	}

	return (tag_block*)block_info_path.back()->fixup_address(element, _field_address_type_5);
}

block_information* tag_block_path::get_block_info() const
{
	return block_info_path.back();
}

long tag_block_path::get_tag_index() const
{
	return tag_index;
}

bool tag_block_path::has_parent_block() const
{
	return block_info_path.back()->get_parent_field() != NULL;
}

/* whether both are the same way, in whichever tags; nothing calls it */
bool tag_block_path::operator==(const tag_block_path& other) const
{
	return block_info_path.size() == other.block_info_path.size() &&
		block_indices.size() == other.block_indices.size() &&
		std::mismatch(block_info_path.begin(), block_info_path.end(), other.block_info_path.begin()).first == block_info_path.end() &&
		std::mismatch(block_indices.begin(), block_indices.end(), other.block_indices.begin()).first == block_indices.end();
}
