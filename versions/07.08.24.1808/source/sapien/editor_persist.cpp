/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_persist.h"
#include "sapien/editor.h"
#include "camera/editor_flying_camera.h"
#include "guerilla/structured_resource.h"
#include "math/real_math.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_persist.cpp"

/* ---------- prototypes */

structured_resource_node &operator<<(structured_resource_node &node, real_point3d const &point);
structured_resource_node &operator<<(structured_resource_node &node, real_euler_angles2d const &angles);
structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, real_point3d &point);
structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, real_euler_angles2d &angles);

/* ---------- types */

class persist_data_holder
{
public:
	struct comp_str
	{
		comp_str(wchar_t const *id) :
			id(id)
		{
		}

		bool operator()(editor_scenario_data *object) const
		{
			return wcscmp(object->get_id(), id) == 0;
		}

		wchar_t const *id;
	};

	void add(editor_scenario_data *object)
	{
		dynamic_array_wrapper<editor_scenario_data *>::iterator iter = std::find_if(persist_objects.begin(), persist_objects.end(), comp_str(object->get_id()));

		match_assert(THIS_FILE, 49, iter==persist_objects.end());

		persist_objects.push_back(object);
	}

	void remove(editor_scenario_data *object)
	{
		dynamic_array_wrapper<editor_scenario_data *>::iterator iter = std::find_if(persist_objects.begin(), persist_objects.end(), comp_str(object->get_id()));

		if (iter != persist_objects.end())
		{
			persist_objects.delete_element(iter - persist_objects.begin());
		}
	}

	void extract(structured_resource_node const &node)
	{
		for (long index = 0; index < persist_objects.size(); index++)
		{
			try
			{
				persist_objects[index]->extract(node[persist_objects[index]->get_id()]);
			}
			catch (...)
			{
			}
		}
	}

private:
	dynamic_array_wrapper<editor_scenario_data *> persist_objects;
};

struct editor_persist_globals
{
	void initialize()
	{
	}

	void dispose()
	{
	}

	CString get_node_name(wchar_t const *name)
	{
		CString node_map_name(name);

		node_map_name.Replace('\\', '_');
		node_map_name.Replace('$', '_');

		return node_map_name;
	}

	void load()
	{
		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(global_scenario_index), -1, map_name, NUMBEROF(map_name)))
		{
			match_assert(THIS_FILE, 102, false);
		}

		structured_resource_document config(L"prefs\\sapien.cfg");
		structured_resource_node const *data = config.load_data();

		if (data)
		{
			try
			{
				extract_holder((*data)[L"MAP_PERSIST_DATA"][get_node_name(map_name)], holders[_persist_data_type_configuration]);
			}
			catch (...)
			{
			}
		}
	}

	/* the name is a guess */
	void extract_holder(structured_resource_node const &node, persist_data_holder &holder)
	{
		holder.extract(node);
	}

	persist_data_holder holders[NUMBER_OF_EDITOR_PERSIST_TYPES];
	wchar_t map_name[256];
};

/* the position of the camera in each map */
class editor_camera_point_proxy :
	public editor_scenario_data
{
public:
	editor_camera_point_proxy()
	{
		editor_register_scenario_data(this, _persist_data_type_configuration);
	}

	~editor_camera_point_proxy()
	{
		editor_deregister_scenario_data(this, _persist_data_type_configuration);
	}

	virtual wchar_t const *get_id()
	{
		return L"map_editor_camera_point";
	}
	virtual void archive(structured_resource_node &node)
	{
		real_euler_angles2d orientation = { 0.0f, 0.0f };

		euler_angles2d_from_vector3d(&orientation, &editor_render_camera.forward);
		node[L"POSITION"] << editor_render_camera.position;
		node[L"ORIENTATION"] << orientation;
	}
	virtual void extract(structured_resource_node const &node)
	{
		structured_resource_node_reader safe_node(node);
		real_point3d position = { 0.0f, 0.0f, 0.0f };
		real_euler_angles2d orientation = { 0.0f, 0.0f };

		safe_node[L"POSITION"] >> position;
		safe_node[L"ORIENTATION"] >> orientation;

		render.camera.position = position;
		editor_camera_set_position(&position, &orientation);
		editor_camera_set_focus(&position, &orientation);
	}
};

/* ---------- globals */

static editor_persist_globals persist_globals;
static editor_camera_point_proxy camera_point_data;

/* ---------- code */

inline structured_resource_node &operator<<(structured_resource_node &node, real_point3d const &point)
{
	node[L"X"] << point.x;
	node[L"Y"] << point.y;
	node[L"Z"] << point.z;

	return node;
}

inline structured_resource_node &operator<<(structured_resource_node &node, real_euler_angles2d const &angles)
{
	node[L"YAW"] << angles.yaw;
	node[L"PITCH"] << angles.pitch;

	return node;
}

void editor_register_scenario_data(editor_scenario_data *object, persist_data_type type)
{
	match_line_base(260);

	match_assert(THIS_FILE, __LINE__Var + 1, type>=0&&type<NUMBER_OF_EDITOR_PERSIST_TYPES);

	persist_globals.holders[type].add(object);
}

void editor_deregister_scenario_data(editor_scenario_data *object, persist_data_type type)
{
	match_line_base(269);

	match_assert(THIS_FILE, __LINE__Var + 1, type>=0&&type<NUMBER_OF_EDITOR_PERSIST_TYPES);

	persist_globals.holders[type].remove(object);
}

inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, real_point3d &point)
{
	node[L"X"] >> point.x;
	node[L"Y"] >> point.y;
	node[L"Z"] >> point.z;

	return node;
}

inline structured_resource_node_reader const &operator>>(structured_resource_node_reader const &node, real_euler_angles2d &angles)
{
	node[L"YAW"] >> angles.yaw;
	node[L"PITCH"] >> angles.pitch;

	return node;
}

void editor_initialize_persist_data()
{
	persist_globals.initialize();
}

void editor_initialize_persist_data_for_new_map()
{
	persist_globals.load();
}

/* since 2007 nothing is saved any more */
void editor_dispose_persist_data_for_new_map()
{
}

void editor_dispose_persist_data()
{
	persist_globals.dispose();
}
