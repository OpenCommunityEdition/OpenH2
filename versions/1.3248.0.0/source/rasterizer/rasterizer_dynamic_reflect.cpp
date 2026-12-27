#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#include "bitmaps/bitmaps.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_dynamic_reflect.cpp"

/* ---------- prototypes */

bool rasterizer_dynamic_reflect_rendering_enabled(void);
bool rasterizer_dynamic_reflect_filtering_enabled(void);
void rasterizer_dynamic_reflect_find_camera_position(void);
void rasterizer_dynamic_reflect_clear_camera_position(void);
void rasterizer_dynamic_reflect_end_face(long face);
static void rasterizer_dynamic_reflect_copy_face(long face);

/* ---------- globals */

static bool dynamic_reflect_rendering_enabled;
static bool dynamic_reflect_filtering_enabled;
static real_point3d dynamic_reflect_camera_position;
static long dynamic_reflect_camera_object_index;

/* ---------- public code */

void rasterizer_dynamic_reflect_set_state(bool rendering_enabled, bool filtering_enabled)
{
	dynamic_reflect_rendering_enabled = rendering_enabled;
	dynamic_reflect_filtering_enabled = filtering_enabled;
}

void rasterizer_dynamic_reflect_begin_face(long face, long face_size, real_point3d const *position, render_camera *camera)
{
	match_assert(THIS_FILE, 117, camera);

	memset(camera, 0, sizeof(render_camera));

	real_point3d const *camera_position = position ? position : &dynamic_reflect_camera_position;
	camera->position = *camera_position;

	if (face_size == 0)
	{
		face_size = g_dynamic_environment_map_resolution;
	}
	match_assert(THIS_FILE, 126, face_size<=rasterizer_globals.screen_bounds.y1-rasterizer_globals.screen_bounds.y0);
	match_assert(THIS_FILE, 127, face_size<=rasterizer_globals.screen_bounds.x1-rasterizer_globals.screen_bounds.x0);

	camera->vertical_field_of_view = 0.5f * _pi;
	camera->viewport_bounds.x0 = 0;
	camera->viewport_bounds.y0 = 0;
	camera->viewport_bounds.x1 = (short)face_size;
	camera->viewport_bounds.y1 = (short)face_size;
	camera->window_bounds = camera->viewport_bounds;
	camera->z_near = rasterizer_clip_defaults.z_near;
	camera->z_far = rasterizer_clip_defaults.z_far;

	switch (face)
	{
	case _cube_map_positive_x:
		camera->forward.i = 1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_negative_x:
		camera->forward.i = -1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_positive_y:
		camera->forward.j = 1.0f;
		camera->up.k = 1.0f;
		break;
	case _cube_map_negative_y:
		camera->forward.j = -1.0f;
		camera->up.k = 1.0f;
		break;
	case _cube_map_positive_z:
		camera->forward.k = 1.0f;
		camera->up.j = 1.0f;
		break;
	case _cube_map_negative_z:
		camera->forward.k = -1.0f;
		camera->up.j = 1.0f;
		break;
	default:
		match_unreachable(THIS_FILE, 166);
	}
}

/* ---------- private code */

/* 2004 copied the primary render target into the face of the cube map here */
