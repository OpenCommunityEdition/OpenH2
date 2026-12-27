/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "effects/lens_flare_definitions.h"
#include "game/players.h"
#include "memory/static_arrays.h"
#include "physics/collisions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "render/render.h"
#include "tag_files/tag_group_tags.h"


/* ---------- constants */

#ifdef DEBUG
#define k_rasterizer_occlusion_maximum_warnings 1
#else
#define k_rasterizer_occlusion_maximum_warnings 16
#endif

#define THIS_FILE "..\\rasterizer\\rasterizer_occlusion.cpp"

#define RASTERIZER_OCCLUSION_ENABLED 1

enum
{
	k_rasterizer_occlusion_player_window_index_bits= 2,
	k_rasterizer_occlusion_attachment_type_bits= 3,
	k_rasterizer_occlusion_attachment_index_bits= 12,
	k_rasterizer_occlusion_attachment_subindex_bits= 6,
	k_rasterizer_occlusion_index_bits= 9,

	k_rasterizer_occlusion_index_none= (1<<k_rasterizer_occlusion_index_bits) - 1,
	k_maximum_rasterizer_occlusions= k_rasterizer_occlusion_index_none,

	k_rasterizer_occlusion_user_data_size= 24,

	k_rasterizer_occlusion_d3d_visibility_test_frame_count= 6,
	k_rasterizer_occlusion_d3d_visibility_test_latency= 2,
	k_rasterizer_maximum_d3d_visibility_test_indices= 0x4000,

	k_rasterizer_occlusion_warning_frame_interval= 120
};

/* These belong to lens flares, which fade. */
enum
{
	k_rasterizer_occlusion_fading_attachment_types= FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky)
};

/* ---------- types */

struct s_rasterizer_occlusion_warning_throttle
{
	long warnings_left;
	long last_warning_frame_index;
};

struct s_rasterizer_occlusion
{
	unsigned long first_person:1;
	unsigned long player_window_index:k_rasterizer_occlusion_player_window_index_bits;
	unsigned long type:k_rasterizer_occlusion_attachment_type_bits;
	unsigned long index:k_rasterizer_occlusion_attachment_index_bits;
	unsigned long subindex:k_rasterizer_occlusion_attachment_subindex_bits;
	unsigned long persistent_occlusion:8;

	unsigned long in_use_flag:1;
	unsigned long valid_for_this_frame_flag:1;
	unsigned long user_data_size:5;
	unsigned long child_occlusion_index:k_rasterizer_occlusion_index_bits;

	unsigned long total_pixel_count;
	byte user_data[k_rasterizer_occlusion_user_data_size];
	IDirect3DQuery9 *d3d_queries[k_rasterizer_occlusion_d3d_visibility_test_frame_count];
	real_point3d center;
	real radius;
	long first_submission_frame_index;
	long last_submission_frame_index;
	long visibility_test_frame_index;
	long visibility_result_frame_index;
	unsigned long visible_pixel_count;
	long unknown60; /* 0x60 */
};

struct s_rasterizer_occlusion_globals
{
	bool enabled;
	bool visibility_tests_enabled;
	bool d3d_queries_unavailable; /* the collision model of the world stands in for them */
	s_rasterizer_occlusion occlusions[k_maximum_rasterizer_occlusions];
	long occlusion_count;
	c_static_flags<k_maximum_rasterizer_occlusions> d3d_visibility_test_flags[k_rasterizer_occlusion_d3d_visibility_test_frame_count];
	long frame_index_at_last_frame_begin;
	long frame_index_at_last_update[MAXIMUM_PLAYER_WINDOWS];
	long player_window_index;
};

/* ---------- prototypes */

static void rasterizer_occlusion_clear_at_index(long occlusion_index);

/* ---------- globals */

s_rasterizer_occlusion_globals g_rasterizer_occlusion_globals;

static real const k_persistent_occlusion_scale= 256.0f;
static real const k_persistent_occlusion_scale_inverse= 1.0f/(k_persistent_occlusion_scale - 1.0f);

/* 70, 1 and 110 degrees, which nothing reads; the names are made up. */
static real const k_degree= 0.0174532925f;
static real const k_occlusion_angle0= 70.0f*k_degree;
static real const k_occlusion_angle1= 1.0f*k_degree;
static real const k_occlusion_angle2= 110.0f*k_degree;

/* ---------- public code */

/* what is drawn where there are no occlusion queries: all of the pixels, or none when something is in front of the center */
long rasterizer_occlusion_get_pixel_count_from_collision(
	s_rasterizer_occlusion const *occlusion)
{
	unsigned long flags= 0;

	SET_FLAG(flags, _collision_test_structure_bit, true);
	SET_FLAG(flags, _collision_test_media_bit, true);
	SET_FLAG(flags, _collision_test_instanced_geometry_bit, true);
	SET_FLAG(flags, _collision_test_objects_bit, true);
	SET_FLAG(flags, _collision_test_front_facing_surfaces_bit, true);
	SET_FLAG(flags, _collision_test_objects_bipeds_bit, true);
	SET_FLAG(flags, _collision_test_objects_vehicles_bit, true);
	SET_FLAG(flags, _collision_test_objects_weapons_bit, true);
	SET_FLAG(flags, _collision_test_objects_equipment_bit, true);
	SET_FLAG(flags, _collision_test_objects_scenery_bit, true);
	SET_FLAG(flags, _collision_test_objects_machines_bit, true);
	SET_FLAG(flags, _collision_test_objects_controls_bit, true);
	SET_FLAG(flags, _collision_test_objects_light_fixtures_bit, true);
	SET_FLAG(flags, _collision_test_objects_crates_bit, true);
	SET_FLAG(flags, _collision_test_objects_creatures_bit, true);
	SET_FLAG(flags, _collision_test_objects_garbage_bit, true);
	SET_FLAG(flags, _collision_test_ignore_two_sided_surfaces_bit, true);
	SET_FLAG(flags, _collision_test_ignore_invisible_surfaces_bit, true);

	real_point3d point= render.camera.position;
	real_vector3d vector;

	vector_from_points3d(&render.camera.position, &occlusion->center, &vector);

	real distance_squared= magnitude_squared3d(&vector);
	real radius_squared= occlusion->radius * occlusion->radius;
	long pixel_count= occlusion->total_pixel_count;

	if (distance_squared<radius_squared)
	{
		return pixel_count;
	}

	real_vector3d horiz_vect;

	cross_product3d(&render.camera.forward, &render.camera.up, &horiz_vect);

	real depth= dot_product3d(&vector, &render.camera.forward);
	real vertical_distance= fabs(dot_product3d(&vector, &render.camera.up)) * 0.98f;
	real horizontal_distance= fabs(dot_product3d(&vector, &horiz_vect)) * 0.98f;

	if (depth<0.000001)
	{
		return 0;
	}

	if (vertical_distance / depth>render.projection.projection_bounds.y1)
	{
		return 0;
	}

	if (horizontal_distance / depth>render.projection.projection_bounds.x1)
	{
		return 0;
	}

	long ignore_object_index= NONE;

	if (render.user_index!=NONE && director_get_perspective(render.user_index)==_director_perspective_first_person)
	{
		ignore_object_index= player_get_unit_index_from_user_index(render.user_index);
	}

	collision_result collision;

	if (collision_test_vector(flags, &point, &vector, ignore_object_index, NONE, &collision) &&
		collision.material_index!=NONE &&
		collision.t * collision.t<(distance_squared - radius_squared) / distance_squared)
	{
		pixel_count= 0;
	}

	return pixel_count;
}

void rasterizer_occlusion_initialize(
	void)
{
	csmemset(&g_rasterizer_occlusion_globals, 0, sizeof(g_rasterizer_occlusion_globals));
	for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
	{
		rasterizer_occlusion_clear_at_index(occlusion_index);
	}
}

void rasterizer_occlusion_dispose(
	void)
{
}

void rasterizer_occlusion_initialize_for_new_map(
	void)
{
	csmemset(&g_rasterizer_occlusion_globals, 0, sizeof(g_rasterizer_occlusion_globals));
	g_rasterizer_occlusion_globals.d3d_queries_unavailable= g_low_quality_bitmaps!=0;
	for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
	{
		rasterizer_occlusion_clear_at_index(occlusion_index);
		if (global_d3d_device)
		{
			for (long query_index= 0; query_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries) && !g_rasterizer_occlusion_globals.d3d_queries_unavailable; query_index++)
			{
				HRESULT hresult= E_FAIL;

				hresult= global_d3d_device->CreateQuery(D3DQUERYTYPE_OCCLUSION, &g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[query_index]);
				if (FAILED(hresult))
				{
					g_rasterizer_occlusion_globals.d3d_queries_unavailable= true;
				}
			}
		}
	}
}

void rasterizer_occlusion_dispose_from_old_map(
	void)
{
	for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
	{
		for (long query_index= 0; query_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries); query_index++)
		{
			if (g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[query_index])
			{
				g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[query_index]->Release();
				g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[query_index]= NULL;
			}
		}
	}
}

void rasterizer_occlusion_frame_begin(
	void)
{
	long frame_index= rasterizer_globals.frame_index;

	if (frame_index>=0 &&
		(rasterizer_screenshot_in_progress() && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin ||
		frame_index>g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin ||
		g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin==0))
	{
		for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 331, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));
			occlusion->valid_for_this_frame_flag= false;
		}

		if (RASTERIZER_OCCLUSION_ENABLED)
		{
			g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin= frame_index;
			g_rasterizer_occlusion_globals.enabled= true;
			g_rasterizer_occlusion_globals.visibility_tests_enabled= !rasterizer_screenshot_in_progress();
		}
		else
		{
			g_rasterizer_occlusion_globals.enabled= false;
		}
	}
	else
	{
		g_rasterizer_occlusion_globals.enabled= false;
	}

	g_rasterizer_occlusion_globals.player_window_index= NONE;
}

void rasterizer_occlusion_player_window_begin(
	long player_window_index)
{
	match_assert(THIS_FILE, 362, g_rasterizer_occlusion_globals.player_window_index==NONE);

	if (player_window_index!=NONE)
	{
		if (g_rasterizer_occlusion_globals.enabled && !global_scene_parameters.depth_range)
		{
			match_assert(THIS_FILE, 369, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
			g_rasterizer_occlusion_globals.player_window_index= player_window_index;
		}
		else
		{
			rasterizer_occlusion_clear(NONE, NONE, NONE);
		}
	}
}

void rasterizer_occlusion_player_window_end(
	void)
{
	g_rasterizer_occlusion_globals.player_window_index= NONE;
}

void rasterizer_occlusion_update_visibility_test_results(
	void)
{
	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.visibility_tests_enabled &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE)
	{
		long frame_index= rasterizer_globals.frame_index;
		long player_window_index= g_rasterizer_occlusion_globals.player_window_index;

		match_assert(THIS_FILE, 406, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 407, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
		match_assert(THIS_FILE, 408, player_window_index==g_rasterizer_occlusion_globals.player_window_index);

		long test_frame= (frame_index + 1) % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

		for (long occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 420, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

			if (player_window_index==occlusion->player_window_index)
			{
				if (occlusion->valid_for_this_frame_flag)
				{
					DWORD zpass_pixel_count= 0;
					HRESULT hresult= D3D_OK;

					match_assert(THIS_FILE, 428, occlusion->in_use_flag);

					if (!g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].test(occlusion_index) || g_rasterizer_occlusion_globals.d3d_queries_unavailable)
					{
						zpass_pixel_count= rasterizer_occlusion_get_pixel_count_from_collision(occlusion);
					}
					else
					{
						hresult= g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[test_frame]->GetData(&zpass_pixel_count, sizeof(zpass_pixel_count), D3DGETDATA_FLUSH);
						if (hresult!=D3D_OK)
						{
							continue;
						}
					}

					occlusion->visibility_result_frame_index= frame_index;
					occlusion->visible_pixel_count= zpass_pixel_count;

					if (occlusion->total_pixel_count>0)
					{
						real visibility= PIN((real)zpass_pixel_count / (real)occlusion->total_pixel_count, 0.0f, 1.0f);
						unsigned long persistent_occlusion= (unsigned long)PIN(visibility * k_persistent_occlusion_scale, 0.0f, k_persistent_occlusion_scale - 1.0f);

						if (TEST_FLAG(k_rasterizer_occlusion_fading_attachment_types, occlusion->type) || occlusion->type==_rasterizer_occlusion_attachment_type_lens_flare_inner)
						{
							long *tag_index= (long *)occlusion->user_data;
							bool fade_in_more_quickly= false;
							bool fade_out_more_quickly= false;

							if (occlusion->user_data_size>=k_rasterizer_occlusion_user_data_size && *tag_index!=NONE)
							{
								s_lens_flare_definition *definition= (s_lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, *tag_index);

								fade_in_more_quickly= TEST_FLAG(definition->flags, _lens_flare_fade_in_more_quickly_bit);
								fade_out_more_quickly= TEST_FLAG(definition->flags, _lens_flare_fade_out_more_quickly_bit);
							}

							if (occlusion->persistent_occlusion>persistent_occlusion)
							{
								if (fade_out_more_quickly)
								{
									occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion * 15) >> 4;
								}
								else
								{
									occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion) >> 1;
								}
							}
							else if (occlusion->persistent_occlusion<persistent_occlusion)
							{
								if (fade_in_more_quickly)
								{
									occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion) >> 1;
								}
								else
								{
									occlusion->persistent_occlusion= (occlusion->persistent_occlusion * 7 + persistent_occlusion) >> 3;
								}
							}
						}
						else
						{
							occlusion->persistent_occlusion= persistent_occlusion;
						}

						if (zpass_pixel_count>0)
						{
							occlusion->persistent_occlusion= MAX(1, occlusion->persistent_occlusion);
						}
					}
					else
					{
						occlusion->persistent_occlusion= 0;
					}
				}
				else
				{
					rasterizer_occlusion_clear_at_index(occlusion_index);
				}
			}
		}

		g_rasterizer_occlusion_globals.frame_index_at_last_update[player_window_index]= frame_index;
	}
}

long rasterizer_occlusion_submit(
	s_rasterizer_occlusion_attachment_info const *attachment,
	void *user_data,
	long user_data_size)
{
	long occlusion_index= NONE;

	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE &&
		!global_window_parameters.is_texture_camera &&
		!global_scene_parameters.depth_range)
	{
		bool found= false;
		long frame_index= rasterizer_globals.frame_index;

		match_assert(THIS_FILE, 565, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 566, attachment);
		match_assert(THIS_FILE, 567, attachment->player_window_index>=0 && attachment->player_window_index<(1<<k_rasterizer_occlusion_player_window_index_bits));
		match_assert(THIS_FILE, 568, attachment->player_window_index==g_rasterizer_occlusion_globals.player_window_index);
		match_assert(THIS_FILE, 569, attachment->type>=0 && attachment->type<k_rasterizer_occlusion_attachment_type_count);
		match_assert(THIS_FILE, 570, attachment->index>=0 && attachment->index<(1<<k_rasterizer_occlusion_attachment_index_bits));
		match_assert(THIS_FILE, 571, attachment->subindex>=0 && attachment->subindex<(1<<k_rasterizer_occlusion_attachment_subindex_bits));
		match_assert(THIS_FILE, 572, user_data || user_data_size==0);
		match_assert(THIS_FILE, 573, user_data_size>=0);

		for (occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 582, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

			if (occlusion->in_use_flag &&
				attachment->first_person==occlusion->first_person &&
				attachment->player_window_index==occlusion->player_window_index &&
				attachment->type==occlusion->type &&
				attachment->index==occlusion->index &&
				attachment->subindex==occlusion->subindex)
			{
				found= true;
				break;
			}
		}

		if (!found)
		{
			for (occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
			{
				s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

				match_assert(THIS_FILE, 606, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

				if (!occlusion->in_use_flag)
				{
					match_assert(THIS_FILE, 610, !occlusion->valid_for_this_frame_flag);

					rasterizer_occlusion_clear_at_index(occlusion_index);
					occlusion->first_person= attachment->first_person!=0;
					occlusion->player_window_index= attachment->player_window_index;
					occlusion->type= attachment->type;
					occlusion->index= attachment->index;
					occlusion->subindex= attachment->subindex;
					g_rasterizer_occlusion_globals.occlusion_count= MAX(occlusion_index + 1, g_rasterizer_occlusion_globals.occlusion_count);
					occlusion->first_submission_frame_index= frame_index;
					found= true;
					break;
				}
			}
		}

		if (found)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 636, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

			occlusion->last_submission_frame_index= frame_index;
			if (occlusion->valid_for_this_frame_flag)
			{
				static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

				match_assert(THIS_FILE, 644, occlusion->in_use_flag);

				if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
				{
					char message[512];

					throttle.warnings_left--;
					throttle.last_warning_frame_index= rasterizer_globals.frame_index;
					csnzprintf(message, sizeof(message), "### WARNING same occlusion submitted twice in one frame!\n"
						"    first person=  %s\n"
						"    player window= %d\n"
						"    type=          %d\n"
						"    index=         %d\n"
						"    subindex=      %d\n",
						attachment->first_person ? "TRUE" : "FALSE",
						attachment->player_window_index,
						attachment->type,
						attachment->index,
						attachment->subindex);
				}
			}
			else
			{
				occlusion->valid_for_this_frame_flag= true;
				occlusion->in_use_flag= true;
				occlusion->user_data_size= user_data_size;
				if (user_data_size>0)
				{
					csmemcpy(occlusion->user_data, user_data, user_data_size);
				}
			}
		}
		else
		{
			static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

			if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
			{
				char message[512];

				throttle.warnings_left--;
				throttle.last_warning_frame_index= rasterizer_globals.frame_index;
				csnzprintf(message, sizeof(message), "### WARNING failed to submit occlusion - no empty slots!\n"
					"    first person=  %s\n"
					"    player window= %d\n"
					"    type=          %d\n"
					"    index=         %d\n"
					"    subindex=      %d\n",
					attachment->first_person ? "TRUE" : "FALSE",
					attachment->player_window_index,
					attachment->type,
					attachment->index,
					attachment->subindex);
			}

			occlusion_index= NONE;
		}
	}

	match_assert(THIS_FILE, 721, occlusion_index==NONE || IN_RANGE(occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1));

	return occlusion_index;
}

void rasterizer_occlusion_link(
	long parent_occlusion_index,
	long child_occlusion_index)
{
	if (g_rasterizer_occlusion_globals.enabled && g_rasterizer_occlusion_globals.player_window_index!=NONE)
	{
		if (IN_RANGE(parent_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1) &&
			(IN_RANGE(child_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1) || child_occlusion_index==NONE))
		{
			s_rasterizer_occlusion *parent_occlusion= &g_rasterizer_occlusion_globals.occlusions[parent_occlusion_index];

			match_assert(THIS_FILE, 738, parent_occlusion_index!=k_rasterizer_occlusion_index_none);
			match_assert(THIS_FILE, 739, child_occlusion_index!=k_rasterizer_occlusion_index_none);

			if (child_occlusion_index!=NONE)
			{
				match_assert(THIS_FILE, 743, g_rasterizer_occlusion_globals.occlusions[child_occlusion_index].child_occlusion_index==k_rasterizer_occlusion_index_none);
				parent_occlusion->child_occlusion_index= child_occlusion_index;
			}
			else
			{
				parent_occlusion->child_occlusion_index= k_rasterizer_occlusion_index_none;
			}
		}
	}
}

void rasterizer_occlusion_iterate(
	long player_window_index,
	unsigned long attachment_type_mask,
	long *occlusion_indices,
	long occlusion_index_count,
	bool submit_visibility_tests,
	long (*callback_func)(void const *occlusion_data, void *user_data))
{
	long frame_index= rasterizer_globals.frame_index;
	HRESULT hresult= D3D_OK;

	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin==frame_index &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE &&
		g_rasterizer_occlusion_globals.player_window_index==player_window_index)
	{
		long test_frame= frame_index % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

		match_assert(THIS_FILE, 776, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
		match_assert(THIS_FILE, 777, VALID_BITS(attachment_type_mask, k_rasterizer_occlusion_attachment_type_count));
		match_assert(THIS_FILE, 778, callback_func);

		if (!occlusion_indices)
		{
			occlusion_index_count= g_rasterizer_occlusion_globals.occlusion_count;
		}

		for (long index= 0; index<occlusion_index_count; index++)
		{
			long occlusion_index= occlusion_indices ? occlusion_indices[index] : index;
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 790, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));
			match_assert(THIS_FILE, 791, occlusion_index<g_rasterizer_occlusion_globals.occlusion_count);

			bool d3d_failed_on_begin_visibility_test= false;
			bool d3d_failed_on_end_visibility_test= false;

			if (occlusion->valid_for_this_frame_flag)
			{
				match_assert(THIS_FILE, 796, occlusion->in_use_flag);

				if (player_window_index==occlusion->player_window_index && TEST_FLAG(attachment_type_mask, occlusion->type))
				{
					if (submit_visibility_tests)
					{
						if (!g_rasterizer_occlusion_globals.d3d_queries_unavailable && hresult==D3D_OK)
						{
							hresult= g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[test_frame]->Issue(D3DISSUE_BEGIN);
							if (hresult!=D3D_OK)
							{
								d3d_failed_on_begin_visibility_test= true;
							}
						}

						if (hresult==D3D_OK)
						{
							occlusion->total_pixel_count= callback_func(occlusion, occlusion->user_data);
							if (!g_rasterizer_occlusion_globals.d3d_queries_unavailable)
							{
								hresult= g_rasterizer_occlusion_globals.occlusions[occlusion_index].d3d_queries[test_frame]->Issue(D3DISSUE_END);
								if (hresult!=D3D_OK)
								{
									d3d_failed_on_end_visibility_test= true;
								}
							}
						}

						occlusion->visibility_test_frame_index= frame_index;

						if (hresult==D3D_OK)
						{
							g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].set(occlusion_index, true);
						}
						else
						{
							static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

							match_assert(THIS_FILE, 840, d3d_failed_on_begin_visibility_test || d3d_failed_on_end_visibility_test);

							if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
							{
								char message[512];

								throttle.warnings_left--;
								throttle.last_warning_frame_index= rasterizer_globals.frame_index;
								csnzprintf(message, sizeof(message), "### WARNING occlusion #%d %sVisibilityTest() failed\n"
									"    current frame index= %d\n"
									"    at first submission= %d\n"
									"    at last submission=  %d\n"
									"    D3D HRESULT=         %d",
									occlusion_index,
									d3d_failed_on_begin_visibility_test ? "Begin" : "End",
									frame_index,
									occlusion->first_submission_frame_index,
									occlusion->last_submission_frame_index,
									hresult);
							}
						}
					}
					else
					{
						callback_func(occlusion, occlusion->user_data);
					}
				}
			}
		}
	}
}

real rasterizer_occlusion_get_persistent_occlusion_fraction(
	void const *occlusion_data,
	bool ignore_child_occlusion)
{
	s_rasterizer_occlusion const *occlusion= (s_rasterizer_occlusion const *)occlusion_data;
	real occlusion_fraction= 1.0f;

	match_assert(THIS_FILE, 889, occlusion_data);

	if (occlusion->valid_for_this_frame_flag && occlusion->in_use_flag)
	{
		occlusion_fraction= PIN(occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);

		if (!ignore_child_occlusion && occlusion->child_occlusion_index!=k_rasterizer_occlusion_index_none)
		{
			if (IN_RANGE(occlusion->child_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1))
			{
				s_rasterizer_occlusion const *child_occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion->child_occlusion_index];

				if (child_occlusion->child_occlusion_index==k_rasterizer_occlusion_index_none &&
					child_occlusion->player_window_index==occlusion->player_window_index &&
					child_occlusion->valid_for_this_frame_flag &&
					child_occlusion->in_use_flag)
				{
					occlusion_fraction*= PIN(child_occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);
				}
				else
				{
					static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

					if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
					{
						throttle.warnings_left--;
						throttle.last_warning_frame_index= rasterizer_globals.frame_index;
					}
				}
			}
			else
			{
				static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

				if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
				{
					throttle.warnings_left--;
					throttle.last_warning_frame_index= rasterizer_globals.frame_index;
				}
			}
		}
	}
	else
	{
		static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

		if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
		{
			throttle.warnings_left--;
			throttle.last_warning_frame_index= rasterizer_globals.frame_index;
		}
	}

	return occlusion_fraction;
}

long rasterizer_occlusion_get_attachment_type(
	void const *occlusion_data)
{
	s_rasterizer_occlusion const *occlusion= (s_rasterizer_occlusion const *)occlusion_data;

	match_assert(THIS_FILE, 968, occlusion_data);

	return occlusion->type;
}

bool rasterizer_occlusion_query(
	long occlusion_index,
	s_rasterizer_occlusion_attachment_info *attachment,
	void *user_data,
	long *user_data_size,
	s_rasterizer_occlusion_result *result)
{
	bool success= false;

	if (g_rasterizer_occlusion_globals.enabled)
	{
		long frame_index= rasterizer_globals.frame_index;
		s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

		match_assert(THIS_FILE, 987, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 988, user_data_size || !user_data);
		match_assert(THIS_FILE, 989, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

		if (occlusion->valid_for_this_frame_flag)
		{
			match_assert(THIS_FILE, 993, occlusion->in_use_flag);

			if (attachment)
			{
				attachment->first_person= (occlusion->first_person==1) ? true : false;
				attachment->player_window_index= occlusion->player_window_index;
				attachment->type= occlusion->type;
				attachment->index= occlusion->index;
				attachment->subindex= occlusion->subindex;
			}

			if (user_data)
			{
				match_assert(THIS_FILE, 1006, occlusion->user_data_size<=k_rasterizer_occlusion_user_data_size);
				csmemcpy(user_data, occlusion->user_data, occlusion->user_data_size);
			}

			if (user_data_size)
			{
				*user_data_size= occlusion->user_data_size;
			}

			if (result)
			{
				long test_frame= (frame_index + 1) % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

				result->total_pixel_count= occlusion->total_pixel_count;
				result->persistent_occlusion_fraction= PIN(occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);
				result->stale= !g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].test(occlusion_index);
			}

			success= true;
		}
	}

	if (!success && result)
	{
		result->total_pixel_count= 0;
		result->persistent_occlusion_fraction= 0.0f;
		result->stale= false;
	}

	return success;
}

void rasterizer_occlusion_clear(
	long player_window_index,
	long attachment_type_mask,
	long attachment_index)
{
	for (long occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
	{
		s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

		match_assert(THIS_FILE, 1053, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

		if ((player_window_index==NONE || player_window_index==occlusion->player_window_index) &&
			/* an original bug: the arguments of TEST_FLAG are the wrong way around */
			(attachment_type_mask==NONE || TEST_FLAG(occlusion->type, attachment_type_mask)) &&
			(attachment_index==NONE || attachment_index==occlusion->index))
		{
			rasterizer_occlusion_clear_at_index(occlusion_index);
		}
	}
}

bool rasterizer_occlusion_set_sphere(
	real_point3d const *center,
	real radius,
	void *occlusion_data)
{
	s_rasterizer_occlusion *occlusion= (s_rasterizer_occlusion *)occlusion_data;

	match_assert(THIS_FILE, 1069, occlusion_data);

	set_real_point3d(&occlusion->center, center->x, center->y, center->z);
	occlusion->radius= radius;

	return g_rasterizer_occlusion_globals.d3d_queries_unavailable;
}

long rasterizer_occlusion_get_count(
	void)
{
	return g_rasterizer_occlusion_globals.occlusion_count;
}

/* ---------- private code */

static void rasterizer_occlusion_clear_at_index(
	long occlusion_index)
{
	s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

	match_assert(THIS_FILE, 1092, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

	for (long history_index= 0; history_index<k_rasterizer_occlusion_d3d_visibility_test_frame_count; history_index++)
	{
		g_rasterizer_occlusion_globals.d3d_visibility_test_flags[history_index].set(occlusion_index, false);
	}

	IDirect3DQuery9 *query[k_rasterizer_occlusion_d3d_visibility_test_frame_count];

	csmemcpy(query, occlusion->d3d_queries, sizeof(query));
	csmemset(occlusion, 0, sizeof(*occlusion));
	csmemcpy(occlusion->d3d_queries, query, sizeof(query));
	occlusion->child_occlusion_index= k_rasterizer_occlusion_index_none;
}
