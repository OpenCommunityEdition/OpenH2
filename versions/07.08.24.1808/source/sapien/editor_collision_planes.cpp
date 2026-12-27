/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_collision_planes.h"
#include "guerilla/structured_resource.h"
#include "sapien/editor_persist.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MAXIMUM_EDITOR_COLLISION_PLANES 10

/* ---------- prototypes */

inline structured_resource_node &operator<<(structured_resource_node &node, s_editor_collision_plane const &plane);
inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, s_editor_collision_plane &plane);

/* ---------- globals */

TAG_FLAGS(editor_collision_plane_flags, 1)
{
	"disabled"
};

TAG_BLOCK(editor_collision_plane_block, MAXIMUM_EDITOR_COLLISION_PLANES, sizeof(s_editor_collision_plane), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &editor_collision_plane_flags },
	{ _field_real, "z" },
	FIELD_TERMINATOR
};

tag_block editor_collision_planes;

/* ---------- types */

/* the planes of each map */
class c_editor_collision_planes_proxy :
	public editor_scenario_data
{
public:
	c_editor_collision_planes_proxy()
	{
		editor_register_scenario_data(this, _persist_data_type_configuration);
	}

	~c_editor_collision_planes_proxy()
	{
		editor_deregister_scenario_data(this, _persist_data_type_configuration);
	}

	virtual wchar_t const *get_id()
	{
		return L"map_editor_collision_planes";
	}

	virtual void archive(structured_resource_node &node)
	{
		node[L"PLANE_COUNT"] << editor_collision_planes.count;

		for (long plane_index = 0; plane_index < editor_collision_planes.count; plane_index++)
		{
			wchar_t plane_name[64];

			csnzprintf(plane_name, NUMBEROF(plane_name), L"PLANE_%d", plane_index);
			node[plane_name] << *TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane);
		}
	}

	virtual void extract(structured_resource_node const &node)
	{
		try
		{
			long plane_count;

			node[L"PLANE_COUNT"] >> plane_count;
			tag_block_resize(&editor_collision_planes, plane_count);

			structured_resource_node_reader safe_node(node);

			for (long plane_index = 0; plane_index < plane_count; plane_index++)
			{
				wchar_t plane_name[64];

				csnzprintf(plane_name, NUMBEROF(plane_name), L"PLANE_%d", plane_index);
				safe_node[plane_name] >> *TAG_BLOCK_GET_ELEMENT(&editor_collision_planes, plane_index, s_editor_collision_plane);
			}
		}
		catch (...)
		{
		}
	}
};

/* ---------- code */

inline structured_resource_node &operator<<(structured_resource_node &node, s_editor_collision_plane const &plane)
{
	node[L"FLAGS"][L"disabled"] << TEST_FLAG(plane.flags, _editor_collision_plane_disabled_bit);
	node[L"Z"] << plane.z;

	return node;
}

void editor_collision_planes_dispose(void)
{
	tag_block_delete_all_elements(&editor_collision_planes);
}

void editor_collision_planes_initialize(void)
{
	static c_editor_collision_planes_proxy proxy;

	tag_block_initialize(&editor_collision_planes, &editor_collision_plane_block);
}

void editor_collision_planes_initialize_for_new_map(void)
{
}

void editor_collision_planes_dispose_from_old_map(void)
{
}

inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, s_editor_collision_plane &plane)
{
	bool flag_value;

	node[L"FLAGS"][L"disabled"] >> flag_value;
	SET_FLAG(plane.flags, _editor_collision_plane_disabled_bit, flag_value);
	node[L"Z"] >> plane.z;

	return node;
}
