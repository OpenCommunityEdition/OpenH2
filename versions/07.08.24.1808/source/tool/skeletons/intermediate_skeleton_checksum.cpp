/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/skeletons/intermediate_skeleton.h"

/* ---------- constants */

enum
{
	HIERARCHY_CHECKSUM_CHILD_ROTATION_BITS = 2
};

/* ---------- prototypes */

static void computeHierarchyChecksumRecursive(array_template<intermediate_skeleton_node> const &nodes, long node_index, unsigned long *checksum);

/* ---------- code */

/* to the right when bit_count is negative */
static void rotate_left(unsigned long *value, long bit_count)
{
	if (bit_count == 0)
	{
		return;
	}

	bool left = bit_count > 0;
	long shift = left ? bit_count : -bit_count;
	unsigned long mask = 0;

	for (long bit_index = 0; bit_index < shift; bit_index++)
	{
		mask = (mask << 1) | 1;
	}

	if (left)
	{
		unsigned long carried_bits = (*value >> (LONG_BITS - shift)) & mask;

		*value = (*value << shift) | carried_bits;
	}
	else
	{
		unsigned long carried_bits = (*value & mask) << (LONG_BITS - shift);

		*value = (*value >> shift) | carried_bits;
	}
}

static unsigned long compute_string_checksum(wchar_t const *string)
{
	unsigned long checksum = 0;

	while (*string)
	{
		rotate_left(&checksum, 1);
		checksum += *string;
		string++;
	}

	return checksum;
}

static void computeHierarchyChecksumRecursive(array_template<intermediate_skeleton_node> const &nodes, long node_index, unsigned long *checksum)
{
	long child_node_index;

	rotate_left(checksum, 1);
	*checksum += compute_string_checksum(nodes.element(node_index).name);
	rotate_left(checksum, HIERARCHY_CHECKSUM_CHILD_ROTATION_BITS);

	for (child_node_index = nodes.element(node_index).first_child_node_index; child_node_index != NONE; child_node_index = nodes.element(child_node_index).next_sibling_node_index)
	{
		computeHierarchyChecksumRecursive(nodes, child_node_index, checksum);
	}

	rotate_left(checksum, -HIERARCHY_CHECKSUM_CHILD_ROTATION_BITS);
}

void intermediate_skeleton::compute_checksum()
{
	checksum = 0;
	if (nodes.size() > 0)
	{
		computeHierarchyChecksumRecursive(nodes, 0, &checksum);
	}
}
