/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_models.h"
#include "render/render.h"
#include "render/render_lod.h"
#include "render/render_objects.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_lod.cpp"

enum
{
	k_maximum_incoming_models = 512,
	k_maximum_rendered_models = 512,
	k_rasterizer_memory_block_size_in_bytes = 64,

	/* a rendered model identifier has the index of the model below the index of its group */
	k_rendered_model_index_bits = 10,
	k_rendered_model_group_index_bits = LONG_BITS - k_rendered_model_index_bits,
	k_maximum_groups_per_frame = 8064
};

static real const k_visible_models_memory_scale = 0.85f;
static real const k_lit_models_memory_scale = 0.5f;
static real const k_default_lod_distances[NUMBER_OF_GEOMETRY_DETAIL_LEVELS] = { 10.0f, 8.0f, 6.0f, 4.0f, 2.0f, 0.0f };

/* ---------- types */

struct s_render_lod_header
{
	byte flags;
	char level_of_detail;
	word fixed_level_of_detail; /* 8.8 */
	real model_alpha;
	real shadow_alpha;
};

struct s_render_lod_incoming_model
{
	s_render_lod_header header;
	long existing_rendered_model_index;
	real desired_level_of_detail;
	s_rasterizer_memory_cost cost;
	void (*build_submission_parameters)(long, unsigned long, s_render_submission_parameters *);
	long model_index;
};

struct s_rendered_model
{
	s_render_lod_header header;
	s_rasterizer_model rasterizer_model;
	long debug_object_index;
};

/* An incoming model that can be degraded; the one that hurts the least comes first. */
struct s_render_lod_incoming_model_reference
{
	word incoming_model_index;
	char degraded_level_of_detail;
	byte pad;
	real suck_factor;
};

struct s_render_lod_profile_globals
{
	long incoming_model_count;
	long adjusted_model_count;
	long incoming_level_of_detail_counts[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	long adjusted_level_of_detail_counts[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	s_rasterizer_memory_cost incoming_cost;
	s_rasterizer_memory_cost adjusted_cost;
};

struct s_render_lod_globals
{
	bool in_frame;
	bool in_player_window;
	bool in_view;
	bool submitting_visible_models;
	bool submitting_lit_models;
	long player_window_count;
	long player_window_index;
	real player_window_memory_scale;
	long rendered_model_count;
	s_rendered_model rendered_models[k_maximum_rendered_models];
	long visible_rendered_models[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_rendered_models)];
	long lit_rendered_models[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_rendered_models)];
	long incoming_model_count;
	s_render_lod_incoming_model incoming_models[k_maximum_incoming_models];
	s_rasterizer_memory_cost cost;
	s_rasterizer_memory_cost target_cost;
	real CPU_memory_importance;
	real GPU_memory_importance;
	real GPU_frontend_importance;
	real CPU_memory_benefit_scale;
	real GPU_memory_benefit_scale;
	real GPU_frontend_benefit_scale;
	long first_frame_group_index;
	long current_group_index;
};

/* ---------- prototypes */

static void render_lod_compute_model_alpha(s_model_level_of_detail const *level_of_detail_definition, real lod_distance, long level_of_detail, real level_of_detail_fraction, real *out_model_alpha, real *out_shadow_alpha);
static long render_lod_compute_level_of_detail(s_model_level_of_detail const *level_of_detail_definition, real lod_distance, real *level_of_detail_fraction);
static bool render_lod_adjust_incoming_model_flags(long object_index, long render_model_index, unsigned long *flags);
static inline void render_lod_build_rendered_model_info(long object_index, long level_of_detail, real model_alpha, real shadow_alpha, long render_model_index, real_matrix4x3 const *node_matrices, char const *region_permutation_indices, s_rendered_model_info *info);
static void render_lod_compute_global_costs(real scale);
static void render_lod_compute_cost(s_render_lod_incoming_model const *incoming_model, bool ignore_memory, s_rasterizer_memory_cost *cost);
static void render_lod_compute_cost_from_submission_parameters(s_render_submission_parameters const *parameters, long level_of_detail, bool ignore_memory, s_rasterizer_memory_cost *cost);
static s_render_lod_incoming_model *render_lod_get_incoming_model(long incoming_model_index);
static inline bool render_lod_compare_incoming_model_references(s_render_lod_incoming_model_reference const *reference_a, s_render_lod_incoming_model_reference const *reference_b, void const *data);
static void render_lod_adjust_incoming_models(void);
static void render_lod_compute_benefit_scales(void);
static inline real render_lod_compute_benefit(s_rasterizer_memory_cost const *higher_cost, s_rasterizer_memory_cost const *lower_cost);
static void render_lod_compute_suck_factor(s_render_lod_incoming_model_reference *reference);
static inline void render_lod_assign_rendered_model_index_to_storage(long rendered_model_index, s_rendered_model_storage *storage);
static long render_lod_get_rendered_model_index_from_storage(s_rendered_model_storage const *storage, long level_of_detail);
static inline long render_lod_get_new_rendered_model_index(unsigned long flags);
static inline void render_lod_delete_rendered_model(long rendered_model_index);
static s_rendered_model *render_lod_get_rendered_model(long rendered_model_index);
static bool render_lod_add_rendered_model(s_render_lod_header const *header, s_render_submission_parameters *parameters, long existing_rendered_model_index);
static long render_lod_visible_models_iterate(long scene_type, void (*iterator)(long, long));
static long render_lod_visible_lit_models_iterate(long scene_type, void (*iterator)(long, long));
static long render_lod_shadow_casting_models_iterate(long scene_type, void (*iterator)(long, long));
static void render_lod_rendered_model_draw(long scene_type, long rendered_model_index);
static void render_lod_profile_update(bool incoming, bool lit);

/* ---------- globals */

s_render_lod_debug_globals render_lod_debug_globals;

static s_render_lod_profile_globals render_lod_profile_globals;
static s_render_lod_globals render_lod_globals;

/* ---------- public code */

void render_lod_initialize(void)
{
	s_rendered_model_storage storage;

	render_lod_globals.player_window_index = NONE;
	render_lod_globals.player_window_count = NONE;
	render_lod_globals.first_frame_group_index = NONE;
	render_lod_globals.current_group_index = 0;
	csmemset(&storage, 0, sizeof(storage));
	match_assert(THIS_FILE, 193, NUMBEROF(storage.rendered_model_identifiers)==MAXIMUM_PLAYER_WINDOWS);
}

void render_lod_frame_begin(long player_window_count)
{
	long const maximum_group_index = MASK(k_rendered_model_group_index_bits) - k_maximum_groups_per_frame;

	match_assert(THIS_FILE, 204, player_window_count>=0 && player_window_count<=MAXIMUM_PLAYER_WINDOWS);
	match_assert(THIS_FILE, 206, !render_lod_globals.in_frame);
	match_assert(THIS_FILE, 207, !render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 208, !render_lod_globals.in_view);
	match_assert(THIS_FILE, 209, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 210, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 211, render_lod_globals.player_window_index==NONE);
	match_assert(THIS_FILE, 212, render_lod_globals.player_window_count==NONE);
	match_assert(THIS_FILE, 213, render_lod_globals.first_frame_group_index==NONE);

	render_lod_globals.in_frame = true;
	render_lod_globals.player_window_count = player_window_count;
	match_assert(THIS_FILE, 218, render_lod_globals.rendered_model_count==0);

	if (render_lod_globals.current_group_index > maximum_group_index)
	{
		render_objects_rendered_model_storage_reset();
		render_lod_globals.current_group_index = 0;
	}

	render_lod_globals.first_frame_group_index = render_lod_globals.current_group_index;
	rasterizer_memory_reset(true);
}

void render_lod_frame_end(void)
{
	match_assert(THIS_FILE, 238, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 239, !render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 240, !render_lod_globals.in_view);
	match_assert(THIS_FILE, 241, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 242, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 243, render_lod_globals.player_window_index==NONE);
	match_assert(THIS_FILE, 244, render_lod_globals.player_window_count>=0);
	match_assert(THIS_FILE, 245, render_lod_globals.first_frame_group_index!=NONE);

	render_lod_globals.in_frame = false;
	render_lod_globals.player_window_count = NONE;
	render_lod_globals.first_frame_group_index = NONE;
	csmemset(render_lod_globals.visible_rendered_models, 0, BIT_VECTOR_SIZE_IN_LONGS(render_lod_globals.rendered_model_count) * sizeof(long));
	csmemset(render_lod_globals.lit_rendered_models, 0, BIT_VECTOR_SIZE_IN_LONGS(render_lod_globals.rendered_model_count) * sizeof(long));
	render_lod_globals.rendered_model_count = 0;
}

void render_lod_player_window_begin(long player_window_index)
{
	match_vassert(THIS_FILE, 264, player_window_index>=0 && player_window_index<render_lod_globals.player_window_count, "object submitted in non-player window - talk to bernie");
	match_assert(THIS_FILE, 266, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 267, !render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 268, !render_lod_globals.in_view);
	match_assert(THIS_FILE, 269, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 270, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 271, render_lod_globals.player_window_index==NONE);

	render_lod_globals.in_player_window = true;
	render_lod_globals.player_window_index = player_window_index;
	render_lod_globals.player_window_memory_scale = PIN((real)(player_window_index + 1) / render_lod_globals.player_window_count, 0.0f, 1.0f);
	csmemset(&render_lod_profile_globals, 0, sizeof(render_lod_profile_globals));
}

void render_lod_player_window_end(void)
{
	match_assert(THIS_FILE, 289, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 290, render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 291, !render_lod_globals.in_view);
	match_assert(THIS_FILE, 292, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 293, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 294, render_lod_globals.player_window_index>=0);

	render_lod_globals.in_player_window = false;
	render_lod_globals.player_window_index = NONE;
}

void render_lod_view_begin(void)
{
	match_assert(THIS_FILE, 305, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 306, render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 307, !render_lod_globals.in_view);
	match_assert(THIS_FILE, 308, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 309, !render_lod_globals.submitting_lit_models);

	render_lod_globals.in_view = true;
}

void render_lod_view_end(void)
{
	match_assert(THIS_FILE, 319, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 320, render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 321, render_lod_globals.in_view);
	match_assert(THIS_FILE, 322, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 323, !render_lod_globals.submitting_lit_models);

	render_lod_globals.in_view = false;
}

void render_lod_visible_models_begin(void)
{
	match_assert(THIS_FILE, 334, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 335, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 337, render_lod_globals.incoming_model_count==0);
	match_assert(THIS_FILE, 339, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 340, render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 341, render_lod_globals.in_view);

	render_lod_compute_global_costs(k_visible_models_memory_scale);
	csmemset(render_lod_globals.visible_rendered_models, 0, BIT_VECTOR_SIZE_IN_LONGS(render_lod_globals.rendered_model_count) * sizeof(long));
	render_lod_globals.submitting_visible_models = true;
}

void render_lod_visible_models_end(void)
{
	long incoming_model_index;
	bool success = true;

	match_assert(THIS_FILE, 359, render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 360, !render_lod_globals.submitting_lit_models);

	profile_attribute_enter_private(1, 2);

	render_lod_profile_update(true, false);
	render_lod_adjust_incoming_models();
	render_lod_profile_update(false, false);

	for (incoming_model_index = 0; incoming_model_index < render_lod_globals.incoming_model_count; incoming_model_index++)
	{
		s_render_lod_incoming_model const *incoming_model = render_lod_get_incoming_model(incoming_model_index);
		s_render_submission_parameters parameters;

		incoming_model->build_submission_parameters(incoming_model->model_index, FLAG(_render_submission_parameters_shader_inputs_bit), &parameters);

		if (parameters.object_index != NONE && incoming_model->header.level_of_detail != NONE)
		{
			match_assert(THIS_FILE, 381, !TEST_FLAG(incoming_model->header.flags, _render_lod_model_no_shadow_bit));
			match_assert(THIS_FILE, 382, !TEST_FLAG(incoming_model->header.flags, _render_lod_model_shadow_carmack_reverse_bit));

			success = render_lod_add_rendered_model(&incoming_model->header, &parameters, incoming_model->existing_rendered_model_index);
		}
	}

	rasterizer_memory_GPU_frontend_allocate_from_cost(&render_lod_globals.cost);
	render_lod_globals.current_group_index++;
	match_assert(THIS_FILE, 398, render_lod_globals.current_group_index>0);
	rasterizer_memory_flush_cache();
	render_lod_globals.submitting_visible_models = false;
	render_lod_globals.incoming_model_count = 0;

	profile_attribute_exit_private(1, 2);
}

void render_lod_lit_models_begin(void)
{
	match_assert(THIS_FILE, 414, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 415, !render_lod_globals.submitting_lit_models);
	match_assert(THIS_FILE, 417, render_lod_globals.incoming_model_count==0);
	match_assert(THIS_FILE, 419, render_lod_globals.in_frame);
	match_assert(THIS_FILE, 420, render_lod_globals.in_player_window);
	match_assert(THIS_FILE, 421, render_lod_globals.in_view);

	render_lod_globals.incoming_model_count = 0;
	render_lod_compute_global_costs(k_lit_models_memory_scale);
	csmemset(render_lod_globals.lit_rendered_models, 0, BIT_VECTOR_SIZE_IN_LONGS(render_lod_globals.rendered_model_count) * sizeof(long));
	render_lod_globals.submitting_lit_models = true;
}

void render_lod_lit_models_end(void)
{
	long incoming_model_index;
	bool success = true;

	match_assert(THIS_FILE, 441, !render_lod_globals.submitting_visible_models);
	match_assert(THIS_FILE, 442, render_lod_globals.submitting_lit_models);

	profile_attribute_enter_private(1, 2);

	render_lod_profile_update(true, true);
	render_lod_adjust_incoming_models();
	render_lod_profile_update(false, true);

	for (incoming_model_index = 0; incoming_model_index < render_lod_globals.incoming_model_count; incoming_model_index++)
	{
		s_render_lod_incoming_model const *incoming_model = render_lod_get_incoming_model(incoming_model_index);
		s_render_submission_parameters parameters;

		incoming_model->build_submission_parameters(incoming_model->model_index, FLAG(_render_submission_parameters_shader_inputs_bit), &parameters);

		if (parameters.object_index != NONE && incoming_model->header.level_of_detail != NONE)
		{
			if (TEST_FLAG(incoming_model->header.flags, _render_lod_model_no_shadow_bit))
			{
				match_assert(THIS_FILE, 465, !TEST_FLAG(incoming_model->header.flags, _render_lod_model_shadow_only_bit));
				match_assert(THIS_FILE, 466, !TEST_FLAG(incoming_model->header.flags, _render_lod_model_shadow_carmack_reverse_bit));
			}

			success = render_lod_add_rendered_model(&incoming_model->header, &parameters, incoming_model->existing_rendered_model_index);
		}
	}

	rasterizer_memory_GPU_frontend_allocate_from_cost(&render_lod_globals.cost);
	render_lod_globals.current_group_index++;
	match_assert(THIS_FILE, 483, render_lod_globals.current_group_index>0);
	rasterizer_memory_flush_cache();
	render_lod_globals.submitting_lit_models = false;
	render_lod_globals.incoming_model_count = 0;

	profile_attribute_exit_private(1, 2);
}

void render_lod_submit_model(void (*build_submission_parameters)(long, unsigned long, s_render_submission_parameters *), long model_index, unsigned long flags)
{
	s_render_submission_parameters parameters;

	profile_attribute_enter_private(1, 2);

	build_submission_parameters(model_index, FLAG(_render_submission_parameters_shader_inputs_bit), &parameters);

	if (render_lod_adjust_incoming_model_flags(parameters.object_index, parameters.render_model_index, &flags))
	{
		if (parameters.object_index != NONE)
		{
			long incoming_model_index = render_lod_globals.incoming_model_count;

			if (incoming_model_index < NUMBEROF(render_lod_globals.incoming_models))
			{
				s_render_lod_incoming_model *new_incoming_model = &render_lod_globals.incoming_models[incoming_model_index];
				long rendered_model_index = NONE;
				long desired_level_of_detail = _geometry_detail_super_high;
				real desired_level_of_detail_fraction = 0.0f;
				real desired_model_alpha = 1.0f;
				real desired_shadow_alpha = 1.0f;

				if (render_lod_debug_globals.forced_level_of_detail > 0)
				{
					desired_level_of_detail = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - render_lod_debug_globals.forced_level_of_detail;
					desired_level_of_detail = PIN(desired_level_of_detail, 0, NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1);
					desired_level_of_detail_fraction = 0.0f;
				}
				else
				{
					object_datum const *object = object_get(parameters.object_index);
					object_definition const *object_definition = object_definition_get(object->definition_index);
					s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);
					s_model_level_of_detail const *level_of_detail_definition = &model_definition->level_of_detail;
					long ultimate_parent_index = object_get_ultimate_parent(parameters.object_index);
					real_point3d center;
					real radius;
					real lod_distance;

					object_get_bounding_sphere(parameters.object_index, &center, &radius);

					if (ultimate_parent_index != parameters.object_index)
					{
						object_datum const *parent_object = object_get(ultimate_parent_index);
						::object_definition const *parent_object_definition = object_definition_get(parent_object->definition_index);

						if (parent_object_definition->object.model.index != NONE)
						{
							s_model_definition const *parent_model_definition = model_definition_get(parent_object_definition->object.model.index);

							level_of_detail_definition = &parent_model_definition->level_of_detail;
							object_get_bounding_sphere(ultimate_parent_index, &center, &radius);
						}
					}

					lod_distance = distance3d(&render.camera.position, &center);
					lod_distance *= render.camera.field_of_view_scale;

					if (render_lod_debug_globals.lod_distance_scale > 0.0f)
					{
						lod_distance *= render_lod_debug_globals.lod_distance_scale;
					}

					desired_level_of_detail = render_lod_compute_level_of_detail(&model_definition->level_of_detail, lod_distance, &desired_level_of_detail_fraction);
					render_lod_compute_model_alpha(level_of_detail_definition, lod_distance, desired_level_of_detail, desired_level_of_detail_fraction, &desired_model_alpha, &desired_shadow_alpha);
				}

				match_assert(THIS_FILE, 593, desired_level_of_detail>=0 && desired_level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
				match_assert(THIS_FILE, 594, desired_level_of_detail_fraction>=0.0f && desired_level_of_detail_fraction<1.0f);
				match_assert(THIS_FILE, 595, desired_model_alpha>=0.f && desired_model_alpha<=1.f);
				match_assert(THIS_FILE, 596, desired_shadow_alpha>=0.f && desired_shadow_alpha<=1.f);

				if (desired_model_alpha > 0.0f)
				{
					rendered_model_index = render_lod_get_rendered_model_index_from_storage(parameters.rendered_model_storage, desired_level_of_detail);

					new_incoming_model->header.flags = (byte)flags;
					new_incoming_model->header.model_alpha = desired_model_alpha;
					new_incoming_model->header.shadow_alpha = desired_shadow_alpha;

					if (rendered_model_index != NONE)
					{
						s_rendered_model const *existing_rendered_model = render_lod_get_rendered_model(rendered_model_index);

						new_incoming_model->header.level_of_detail = existing_rendered_model->header.level_of_detail;
						new_incoming_model->desired_level_of_detail = existing_rendered_model->header.level_of_detail;
					}
					else
					{
						new_incoming_model->header.level_of_detail = (char)desired_level_of_detail;
						new_incoming_model->desired_level_of_detail = desired_level_of_detail + desired_level_of_detail_fraction;
					}

					new_incoming_model->header.fixed_level_of_detail = (word)PIN(real_to_long_floor(new_incoming_model->desired_level_of_detail * 256.0f), 0, UNSIGNED_SHORT_MAX);
					new_incoming_model->existing_rendered_model_index = rendered_model_index;
					new_incoming_model->build_submission_parameters = build_submission_parameters;
					new_incoming_model->model_index = model_index;
					render_lod_compute_cost(new_incoming_model, new_incoming_model->existing_rendered_model_index != NONE, &new_incoming_model->cost);
					rasterizer_memory_add_cost(&new_incoming_model->cost, &render_lod_globals.cost);
					render_lod_globals.incoming_model_count++;
				}
			}
		}
		else
		{
			/* first person models are drawn at once */
			long level_of_detail = _geometry_detail_super_high;
			long existing_rendered_model_index = render_lod_get_rendered_model_index_from_storage(parameters.rendered_model_storage, level_of_detail);
			s_rasterizer_memory_cost current_cost;
			s_rasterizer_memory_cost cost;

			render_lod_compute_cost_from_submission_parameters(&parameters, level_of_detail, existing_rendered_model_index != NONE, &cost);
			cost.GPU_frontend_cost = 0.0f;
			current_cost = render_lod_globals.cost;
			rasterizer_memory_add_cost(&cost, &current_cost);

			if (rasterizer_memory_compare_costs(&current_cost, &render_lod_globals.target_cost, true))
			{
				s_render_lod_header header;

				csmemset(&header, 0, sizeof(header));
				header.level_of_detail = (char)level_of_detail;
				header.model_alpha = 1.0f;
				header.shadow_alpha = 1.0f;
				header.flags = (byte)flags;

				if (render_lod_add_rendered_model(&header, &parameters, existing_rendered_model_index))
				{
					rasterizer_memory_add_cost(&cost, &render_lod_globals.cost);
				}
			}
		}
	}

	profile_attribute_exit_private(1, 2);
}

void rendered_model_storage_initialize(s_rendered_model_storage *storage)
{
	match_assert(THIS_FILE, 705, storage);

	csmemset(storage, NONE, sizeof(*storage));
}

long rendered_models_draw(long scene_type)
{
	return render_lod_rendered_models_iterate(scene_type, render_lod_rendered_model_draw);
}

s_rasterizer_model *rendered_model_get_rasterizer_model(long rendered_model_index)
{
	s_rendered_model *rendered_model = render_lod_get_rendered_model(rendered_model_index);

	return &rendered_model->rasterizer_model;
}

bool render_lod_distances_valid(real const *max_distances)
{
	bool valid = false;

	match_assert(THIS_FILE, 732, max_distances);

	if (max_distances[0] > 0.0f
		&& max_distances[1] <= max_distances[0]
		&& max_distances[2] <= max_distances[1]
		&& max_distances[3] <= max_distances[2]
		&& max_distances[4] <= max_distances[3]
		&& max_distances[5] == 0.0f)
	{
		valid = true;
	}

	return valid;
}

void render_lod_set_default_distances(real *max_distances)
{
	match_assert(THIS_FILE, 752, max_distances);

	csmemcpy(max_distances, k_default_lod_distances, sizeof(k_default_lod_distances));
}

/* ---------- private code */

static void render_lod_compute_model_alpha(s_model_level_of_detail const *level_of_detail_definition, real lod_distance, long level_of_detail, real level_of_detail_fraction, real *out_model_alpha, real *out_shadow_alpha)
{
	real shadow_alpha = 1.0f;
	real model_alpha = 1.0f;
	real shadow_fade_transition_distance;
	real shadow_cutoff_distance;

	match_assert(THIS_FILE, 771, level_of_detail_definition);
	match_assert(THIS_FILE, 772, out_model_alpha);
	match_assert(THIS_FILE, 773, out_shadow_alpha);

	shadow_fade_transition_distance = 10.0f;
	shadow_cutoff_distance = level_of_detail_definition->cutoff_distances[PIN(level_of_detail_definition->shadow_fade_distance, 0, _geometry_detail_super_high)];

	if (lod_distance >= shadow_cutoff_distance + shadow_fade_transition_distance)
	{
		shadow_alpha = 0.0f;
	}
	else if (lod_distance > shadow_cutoff_distance)
	{
		shadow_alpha = 1.0f - (lod_distance - shadow_cutoff_distance) / shadow_fade_transition_distance;
		shadow_alpha = PIN(shadow_alpha, 0.0f, 1.0f);
	}

	if (level_of_detail_definition->disappear_distance > 0.0f)
	{
		if (lod_distance >= level_of_detail_definition->disappear_distance)
		{
			model_alpha = 0.0f;
		}
		else if (lod_distance > level_of_detail_definition->begin_fade_distance)
		{
			model_alpha = 1.0f - (lod_distance - level_of_detail_definition->begin_fade_distance) / (level_of_detail_definition->disappear_distance - level_of_detail_definition->begin_fade_distance);
		}
	}

	*out_model_alpha = model_alpha;
	*out_shadow_alpha = MIN(model_alpha, shadow_alpha);
}

static long render_lod_compute_level_of_detail(s_model_level_of_detail const *level_of_detail_definition, real lod_distance, real *level_of_detail_fraction)
{
	real maximum_lod_fraction = 0.9999f;
	long level_of_detail = 0;
	real distance_cutoffs[NUMBER_OF_GEOMETRY_DETAIL_LEVELS];
	real maximum_visible_distance;

	match_assert(THIS_FILE, 843, level_of_detail_fraction);
	*level_of_detail_fraction = maximum_lod_fraction;

	if (level_of_detail_definition && render_lod_distances_valid(level_of_detail_definition->cutoff_distances))
	{
		csmemcpy(distance_cutoffs, level_of_detail_definition->cutoff_distances, sizeof(distance_cutoffs));
		maximum_visible_distance = level_of_detail_definition->disappear_distance;
	}
	else
	{
		csmemcpy(distance_cutoffs, k_default_lod_distances, sizeof(distance_cutoffs));
		maximum_visible_distance = 0.0f;
	}

	match_assert(THIS_FILE, 863, render_lod_distances_valid(distance_cutoffs));
	match_assert(THIS_FILE, 864, lod_distance>=0.0f);

	for (level_of_detail = 0; level_of_detail < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; level_of_detail++)
	{
		real cutoff_distance = distance_cutoffs[level_of_detail];

		if (lod_distance > cutoff_distance || cutoff_distance == 0.0f)
		{
			if (level_of_detail == 0)
			{
				if (maximum_visible_distance > cutoff_distance)
				{
					*level_of_detail_fraction = PIN((maximum_visible_distance - lod_distance) / (maximum_visible_distance - cutoff_distance), 0.0f, maximum_lod_fraction);
				}
				else
				{
					*level_of_detail_fraction = maximum_lod_fraction;
				}
			}
			else
			{
				real previous_cutoff_distance = distance_cutoffs[level_of_detail - 1];

				match_assert(THIS_FILE, 893, previous_cutoff_distance>cutoff_distance);
				match_assert(THIS_FILE, 894, lod_distance<=previous_cutoff_distance);
				*level_of_detail_fraction = PIN((previous_cutoff_distance - lod_distance) / (previous_cutoff_distance - cutoff_distance), 0.0f, maximum_lod_fraction);
			}
			break;
		}
	}

	match_assert(THIS_FILE, 904, level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	return level_of_detail;
}

static bool render_lod_adjust_incoming_model_flags(long object_index, long render_model_index, unsigned long *flags)
{
	bool result = true;

	match_assert(THIS_FILE, 918, object_index!=NONE || render_model_index!=NONE);
	match_assert(THIS_FILE, 919, flags);

	if (render_lod_globals.submitting_lit_models)
	{
		if (TEST_FLAG(*flags, _render_lod_model_no_shadow_bit))
		{
			match_assert(THIS_FILE, 926, !TEST_FLAG(*flags, _render_lod_model_shadow_only_bit));
			match_assert(THIS_FILE, 928, !TEST_FLAG(*flags, _render_lod_model_shadow_carmack_reverse_bit));
		}

		if (!TEST_FLAG(*flags, _render_lod_model_no_shadow_bit))
		{
			long shadow_render_model_index;
			char const *shadow_region_permutation_indices;

			if (object_index != NONE)
			{
				object_datum const *object = object_get(object_index);
				object_definition const *object_definition = object_definition_get(object->definition_index);
				s_model_definition const *model_definition = model_definition_get(object_definition->object.model.index);

				shadow_render_model_index = model_definition->render_model.index;
				shadow_region_permutation_indices = object->object.region_states;
			}
			else
			{
				shadow_render_model_index = render_model_index;
				shadow_region_permutation_indices = NULL;
			}

			match_assert(THIS_FILE, 953, render_model_check_shadow_manifold(shadow_render_model_index, shadow_region_permutation_indices));
		}

		if (TEST_FLAG(*flags, _render_lod_model_no_shadow_bit) && TEST_FLAG(*flags, _render_lod_model_shadow_only_bit))
		{
			result = false;
		}
	}
	else
	{
		match_assert(THIS_FILE, 967, !TEST_FLAG(*flags, _render_lod_model_no_shadow_bit));
		match_assert(THIS_FILE, 969, !TEST_FLAG(*flags, _render_lod_model_shadow_only_bit));
		match_assert(THIS_FILE, 971, !TEST_FLAG(*flags, _render_lod_model_shadow_carmack_reverse_bit));
	}

	return result;
}

static inline void render_lod_build_rendered_model_info(long object_index, long level_of_detail, real model_alpha, real shadow_alpha, long render_model_index, real_matrix4x3 const *node_matrices, char const *region_permutation_indices, s_rendered_model_info *info)
{
	match_assert(THIS_FILE, 988, info);

	info->object_index = object_index;
	info->level_of_detail = level_of_detail;
	info->model_alpha = model_alpha;
	info->shadow_alpha = shadow_alpha;
	info->render_model_index = render_model_index;
	info->node_matrices = node_matrices;
	info->region_permutation_indices = region_permutation_indices;
}

static void render_lod_compute_global_costs(real scale)
{
	match_assert(THIS_FILE, 1004, scale>0.0f && scale<=1.0f);

	rasterizer_memory_zero_cost(&render_lod_globals.cost);
	rasterizer_memory_set_cost(
		&render_lod_globals.target_cost,
		render_lod_globals.player_window_memory_scale * scale,
		rasterizer_memory_bytes_remaining(_rasterizer_memory_pool_CPU),
		rasterizer_memory_bytes_remaining(_rasterizer_memory_pool_GPU),
		rasterizer_memory_GPU_frontend_remaining());

	if (render_lod_debug_globals.maximum_CPU_memory_in_kilobytes > 0)
	{
		render_lod_globals.target_cost.CPU_memory_in_blocks = (word)MIN(render_lod_globals.target_cost.CPU_memory_in_blocks, render_lod_debug_globals.maximum_CPU_memory_in_kilobytes * 1024 / k_rasterizer_memory_block_size_in_bytes);
	}

	if (render_lod_debug_globals.maximum_GPU_memory_in_kilobytes > 0)
	{
		render_lod_globals.target_cost.GPU_memory_in_blocks = (word)MIN(render_lod_globals.target_cost.GPU_memory_in_blocks, render_lod_debug_globals.maximum_GPU_memory_in_kilobytes * 1024 / k_rasterizer_memory_block_size_in_bytes);
	}

	if (render_lod_debug_globals.maximum_GPU_frontend_cost > 0.0f)
	{
		render_lod_globals.target_cost.GPU_frontend_cost = MIN(render_lod_globals.target_cost.GPU_frontend_cost, render_lod_debug_globals.maximum_GPU_frontend_cost);
	}
}

static void render_lod_compute_cost(s_render_lod_incoming_model const *incoming_model, bool ignore_memory, s_rasterizer_memory_cost *cost)
{
	s_render_submission_parameters parameters;

	match_assert(THIS_FILE, 1047, incoming_model);
	match_assert(THIS_FILE, 1048, cost);

	incoming_model->build_submission_parameters(incoming_model->model_index, 0, &parameters);
	render_lod_compute_cost_from_submission_parameters(&parameters, incoming_model->header.level_of_detail, ignore_memory, cost);
}

static void render_lod_compute_cost_from_submission_parameters(s_render_submission_parameters const *parameters, long level_of_detail, bool ignore_memory, s_rasterizer_memory_cost *cost)
{
	s_rendered_model_info info;

	match_assert(THIS_FILE, 1072, parameters);
	match_assert(THIS_FILE, 1073, cost);

	render_lod_build_rendered_model_info(parameters->object_index, level_of_detail, 1.0f, 1.0f, parameters->render_model_index, NULL, parameters->region_permutation_indices, &info);
	rasterizer_model_compute_cost(&info, ignore_memory, cost);
}

static s_render_lod_incoming_model *render_lod_get_incoming_model(long incoming_model_index)
{
	match_assert(THIS_FILE, 1093, incoming_model_index>=0);
	match_assert(THIS_FILE, 1094, incoming_model_index<render_lod_globals.incoming_model_count);
	match_assert(THIS_FILE, 1095, incoming_model_index<NUMBEROF(render_lod_globals.incoming_models));

	return &render_lod_globals.incoming_models[incoming_model_index];
}

static inline bool render_lod_compare_incoming_model_references(s_render_lod_incoming_model_reference const *reference_a, s_render_lod_incoming_model_reference const *reference_b, void const *data)
{
	match_assert(THIS_FILE, 1105, reference_a);
	match_assert(THIS_FILE, 1106, reference_b);

	return reference_a->suck_factor > reference_b->suck_factor;
}

static void render_lod_adjust_incoming_models(void)
{
	if (render_lod_globals.incoming_model_count > 0 && !rasterizer_memory_compare_costs(&render_lod_globals.cost, &render_lod_globals.target_cost, false))
	{
		s_render_lod_incoming_model_reference references[k_maximum_incoming_models];
		long reference_count = 0;
		long incoming_model_index;

		render_lod_compute_benefit_scales();

		for (incoming_model_index = 0; incoming_model_index < render_lod_globals.incoming_model_count; incoming_model_index++)
		{
			s_render_lod_incoming_model const *incoming_model = render_lod_get_incoming_model(incoming_model_index);

			if (incoming_model->existing_rendered_model_index == NONE)
			{
				s_render_lod_incoming_model_reference *reference = &references[reference_count++];

				reference->incoming_model_index = (word)incoming_model_index;
				render_lod_compute_suck_factor(reference);
			}
		}

		if (reference_count > 0)
		{
			qsort_elements(references, reference_count, sizeof(references[0]), (sort_elements_compare_function)render_lod_compare_incoming_model_references, NULL);

			while (true)
			{
				s_render_lod_incoming_model_reference *reference = references;
				s_render_lod_incoming_model *incoming_model = render_lod_get_incoming_model(reference->incoming_model_index);
				s_rasterizer_memory_cost cost;

				match_assert(THIS_FILE, 1161, incoming_model->existing_rendered_model_index==NONE);
				match_assert(THIS_FILE, 1162, incoming_model->header.level_of_detail>reference->degraded_level_of_detail);

				incoming_model->header.level_of_detail = reference->degraded_level_of_detail;
				render_lod_compute_cost(incoming_model, false, &cost);
				rasterizer_memory_add_cost_difference(&cost, &incoming_model->cost, &render_lod_globals.cost);
				incoming_model->cost = cost;

				if (incoming_model->header.level_of_detail >= 0)
				{
					s_render_lod_incoming_model_reference degraded_reference = *reference;
					long reference_index;

					render_lod_compute_suck_factor(&degraded_reference);

					for (reference_index = 0; reference_index < reference_count; reference_index++)
					{
						if (reference_index + 1 < reference_count && references[reference_index + 1].suck_factor < degraded_reference.suck_factor)
						{
							references[reference_index] = references[reference_index + 1];
						}
						else
						{
							references[reference_index] = degraded_reference;
							break;
						}
					}

					for (reference_index = 0; reference_index < reference_count - 1; reference_index++)
					{
						match_assert(THIS_FILE, 1208, references[reference_index].suck_factor<=references[reference_index + 1].suck_factor);
					}
				}
				else
				{
					long reference_index;

					reference_count--;

					for (reference_index = 0; reference_index < reference_count; reference_index++)
					{
						references[reference_index] = references[reference_index + 1];
					}
				}

				if (reference_count > 0)
				{
					bool success = rasterizer_memory_compare_costs(&render_lod_globals.cost, &render_lod_globals.target_cost, false);

					if (success)
					{
						break;
					}
				}
				else
				{
					break;
				}
			}
		}
	}
}

static void render_lod_compute_benefit_scales(void)
{
	real minimum_usage_ratio = 0.03125f;
	real maximum_usage_ratio = 4.0f;
	real CPU_overrun = (real)render_lod_globals.cost.CPU_memory_in_blocks - (real)render_lod_globals.target_cost.CPU_memory_in_blocks;
	real GPU_overrun = (real)render_lod_globals.cost.GPU_memory_in_blocks - (real)render_lod_globals.target_cost.GPU_memory_in_blocks;
	real frontend_overrun = render_lod_globals.cost.GPU_frontend_cost - render_lod_globals.target_cost.GPU_frontend_cost;

	if (render_lod_globals.target_cost.CPU_memory_in_blocks > 0)
	{
		render_lod_globals.CPU_memory_importance = PIN(CPU_overrun / render_lod_globals.target_cost.CPU_memory_in_blocks, 0.0f, maximum_usage_ratio);
	}
	else
	{
		render_lod_globals.CPU_memory_importance = maximum_usage_ratio;
	}

	if (render_lod_globals.target_cost.GPU_memory_in_blocks > 0)
	{
		render_lod_globals.GPU_memory_importance = PIN(GPU_overrun / render_lod_globals.target_cost.GPU_memory_in_blocks, 0.0f, maximum_usage_ratio);
	}
	else
	{
		render_lod_globals.GPU_memory_importance = maximum_usage_ratio;
	}

	if (render_lod_globals.target_cost.GPU_frontend_cost > 0.0f)
	{
		render_lod_globals.GPU_frontend_importance = PIN(frontend_overrun / render_lod_globals.target_cost.GPU_frontend_cost, 0.0f, maximum_usage_ratio);
	}
	else
	{
		render_lod_globals.GPU_frontend_importance = maximum_usage_ratio;
	}

	{
		real normalizing_factor = MAX(render_lod_globals.CPU_memory_importance, MAX(render_lod_globals.GPU_memory_importance, render_lod_globals.GPU_frontend_importance));

		match_assert(THIS_FILE, 1313, normalizing_factor>0.0f);

		render_lod_globals.CPU_memory_importance = MAX(render_lod_globals.CPU_memory_importance / normalizing_factor, minimum_usage_ratio);
		render_lod_globals.GPU_memory_importance = MAX(render_lod_globals.GPU_memory_importance / normalizing_factor, minimum_usage_ratio);
		render_lod_globals.GPU_frontend_importance = MAX(render_lod_globals.GPU_frontend_importance / normalizing_factor, minimum_usage_ratio);
	}

	render_lod_globals.CPU_memory_benefit_scale = 0.0f;
	render_lod_globals.GPU_memory_benefit_scale = 0.0f;
	render_lod_globals.GPU_frontend_benefit_scale = 0.0f;

	if (render_lod_globals.cost.CPU_memory_in_blocks > 0)
	{
		render_lod_globals.CPU_memory_benefit_scale = render_lod_globals.CPU_memory_importance / render_lod_globals.cost.CPU_memory_in_blocks;
	}

	if (render_lod_globals.cost.GPU_memory_in_blocks > 0)
	{
		render_lod_globals.GPU_memory_benefit_scale = render_lod_globals.GPU_memory_importance / render_lod_globals.cost.GPU_memory_in_blocks;
	}

	if (render_lod_globals.cost.GPU_frontend_cost > 0.0f)
	{
		render_lod_globals.GPU_frontend_benefit_scale = render_lod_globals.GPU_frontend_importance / render_lod_globals.cost.GPU_frontend_cost;
	}
}

static inline real render_lod_compute_benefit(s_rasterizer_memory_cost const *higher_cost, s_rasterizer_memory_cost const *lower_cost)
{
	real benefit = 1.0f;

	if (!render_lod_debug_globals.ignore_cost_benefit)
	{
		real CPU_memory_benefit = MAX(0.0f, (real)higher_cost->CPU_memory_in_blocks - (real)lower_cost->CPU_memory_in_blocks);
		real GPU_memory_benefit = MAX(0.0f, (real)higher_cost->GPU_memory_in_blocks - (real)lower_cost->GPU_memory_in_blocks);
		real GPU_frontend_benefit = MAX(0.0f, higher_cost->GPU_frontend_cost - lower_cost->GPU_frontend_cost);

		match_assert(THIS_FILE, 1362, render_lod_globals.CPU_memory_benefit_scale>=0.0f);
		match_assert(THIS_FILE, 1363, render_lod_globals.GPU_memory_benefit_scale>=0.0f);
		match_assert(THIS_FILE, 1364, render_lod_globals.GPU_frontend_benefit_scale>=0.0f);

		benefit += CPU_memory_benefit * render_lod_globals.CPU_memory_benefit_scale;
		benefit += GPU_memory_benefit * render_lod_globals.GPU_memory_benefit_scale;
		benefit += GPU_frontend_benefit * render_lod_globals.GPU_frontend_benefit_scale;
	}

	return benefit;
}

static void render_lod_compute_suck_factor(s_render_lod_incoming_model_reference *reference)
{
	s_render_lod_incoming_model const *incoming_model = NULL;
	s_render_submission_parameters parameters;
	s_rendered_model_info info;

	match_assert(THIS_FILE, 1382, reference);

	incoming_model = render_lod_get_incoming_model(reference->incoming_model_index);
	incoming_model->build_submission_parameters(incoming_model->model_index, 0, &parameters);
	render_lod_build_rendered_model_info(
		parameters.object_index,
		incoming_model->header.level_of_detail,
		incoming_model->header.model_alpha,
		incoming_model->header.shadow_alpha,
		parameters.render_model_index,
		parameters.node_matrices,
		parameters.region_permutation_indices,
		&info);

	while (true)
	{
		rasterizer_model_degrade_level_of_detail(&info);

		if (info.level_of_detail >= 0)
		{
			real benefit = 0.0f;
			s_rasterizer_memory_cost cost;

			rasterizer_model_compute_cost(&info, false, &cost);
			benefit = render_lod_compute_benefit(&incoming_model->cost, &cost);

			if (benefit > 0.0f)
			{
				real loss = incoming_model->desired_level_of_detail - info.level_of_detail;

				reference->degraded_level_of_detail = (char)info.level_of_detail;
				reference->suck_factor = loss / benefit;
				match_assert(THIS_FILE, 1426, reference->suck_factor>=0.0f);
				break;
			}
		}
		else
		{
			reference->degraded_level_of_detail = NONE;
			reference->suck_factor = incoming_model->desired_level_of_detail + 1000.0f;
			break;
		}
	}
}

static inline void render_lod_assign_rendered_model_index_to_storage(long rendered_model_index, s_rendered_model_storage *storage)
{
	match_assert(THIS_FILE, 1445, rendered_model_index>=0 && rendered_model_index<render_lod_globals.rendered_model_count);
	match_assert(THIS_FILE, 1446, storage);

	if (render_lod_globals.player_window_index >= 0 && render_lod_globals.player_window_index < NUMBEROF(storage->rendered_model_identifiers))
	{
		storage->rendered_model_identifiers[render_lod_globals.player_window_index] = rendered_model_index | (render_lod_globals.current_group_index << k_rendered_model_index_bits);
	}
}

static long render_lod_get_rendered_model_index_from_storage(s_rendered_model_storage const *storage, long level_of_detail)
{
	long rendered_model_index = NONE;
	long best_existing_level_of_detail = NUMBER_OF_GEOMETRY_DETAIL_LEVELS;
	long player_window_index;

	match_assert(THIS_FILE, 1469, storage);

	for (player_window_index = 0; player_window_index < NUMBEROF(storage->rendered_model_identifiers); player_window_index++)
	{
		long rendered_model_identifier = storage->rendered_model_identifiers[player_window_index];

		if (rendered_model_identifier != NONE)
		{
			long group_index = (rendered_model_identifier >> k_rendered_model_index_bits) & MASK(k_rendered_model_group_index_bits);

			if (group_index >= render_lod_globals.first_frame_group_index && group_index <= render_lod_globals.current_group_index)
			{
				long test_rendered_model_index = rendered_model_identifier & MASK(k_rendered_model_index_bits);

				if (player_window_index == render_lod_globals.player_window_index)
				{
					rendered_model_index = test_rendered_model_index;
					break;
				}
				else
				{
					s_rendered_model const *rendered_model = render_lod_get_rendered_model(test_rendered_model_index);

					if (rendered_model->header.level_of_detail >= level_of_detail && rendered_model->header.level_of_detail < best_existing_level_of_detail)
					{
						best_existing_level_of_detail = rendered_model->header.level_of_detail;
						rendered_model_index = test_rendered_model_index;
					}
				}
			}
		}
	}

	match_assert(THIS_FILE, 1506, rendered_model_index<render_lod_globals.rendered_model_count);

	return rendered_model_index;
}

static inline long render_lod_get_new_rendered_model_index(unsigned long flags)
{
	long rendered_model_index = NONE;

	if (render_lod_globals.rendered_model_count < NUMBEROF(render_lod_globals.rendered_models))
	{
		rendered_model_index = render_lod_globals.rendered_model_count++;
	}

	return rendered_model_index;
}

static inline void render_lod_delete_rendered_model(long rendered_model_index)
{
	match_assert(THIS_FILE, 1531, render_lod_globals.rendered_model_count>0);
	match_assert(THIS_FILE, 1532, rendered_model_index==render_lod_globals.rendered_model_count-1);

	render_lod_globals.rendered_model_count--;
}

static s_rendered_model *render_lod_get_rendered_model(long rendered_model_index)
{
	match_assert(THIS_FILE, 1541, rendered_model_index>=0);
	match_assert(THIS_FILE, 1542, rendered_model_index<render_lod_globals.rendered_model_count);
	match_assert(THIS_FILE, 1543, rendered_model_index<NUMBEROF(render_lod_globals.rendered_models));

	return &render_lod_globals.rendered_models[rendered_model_index];
}

static bool render_lod_add_rendered_model(s_render_lod_header const *header, s_render_submission_parameters *parameters, long existing_rendered_model_index)
{
	bool result = true;
	long rendered_model_index = NONE;

	match_assert(THIS_FILE, 1556, parameters);
	match_assert(THIS_FILE, 1557, header);
	match_assert(THIS_FILE, 1558, header->level_of_detail>=0 && header->level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

	if (existing_rendered_model_index == NONE)
	{
		rendered_model_index = render_lod_get_new_rendered_model_index(header->flags);

		if (rendered_model_index != NONE)
		{
			s_rendered_model *rendered_model = render_lod_get_rendered_model(rendered_model_index);
			s_rendered_model_info info;

			rendered_model->header = *header;
			render_lod_build_rendered_model_info(
				parameters->object_index,
				header->level_of_detail,
				header->model_alpha,
				header->shadow_alpha,
				parameters->render_model_index,
				parameters->node_matrices,
				parameters->region_permutation_indices,
				&info);

			if (rasterizer_model_process(parameters, &info, TEST_FLAG(header->flags, _render_lod_model_shadow_carmack_reverse_bit), &rendered_model->rasterizer_model))
			{
				render_lod_assign_rendered_model_index_to_storage(rendered_model_index, parameters->rendered_model_storage);
				rendered_model->debug_object_index = parameters->object_index;
			}
			else
			{
				render_lod_delete_rendered_model(rendered_model_index);
				rendered_model_index = NONE;
			}
		}
	}
	else
	{
		s_rendered_model const *rendered_model;

		rendered_model_index = existing_rendered_model_index;
		rendered_model = render_lod_get_rendered_model(existing_rendered_model_index);
		match_assert(THIS_FILE, 1613, rendered_model->debug_object_index==parameters->object_index);
	}

	if (rendered_model_index != NONE)
	{
		s_rendered_model *rendered_model = render_lod_get_rendered_model(rendered_model_index);

		match_assert(THIS_FILE, 1624, rendered_model->header.level_of_detail==header->level_of_detail);

		rendered_model->header.flags = header->flags;
		rendered_model->rasterizer_model.shadow_carmack_reverse = TEST_FLAG(header->flags, _render_lod_model_shadow_carmack_reverse_bit);

		if (render_lod_globals.submitting_visible_models)
		{
			BIT_VECTOR_SET_FLAG(render_lod_globals.visible_rendered_models, rendered_model_index, true);
		}

		if (render_lod_globals.submitting_lit_models)
		{
			BIT_VECTOR_SET_FLAG(render_lod_globals.lit_rendered_models, rendered_model_index, true);
		}
	}
	else
	{
		result = false;
	}

	return result;
}

long render_lod_rendered_models_iterate(long scene_type, void (*iterator)(long, long))
{
	long count = 0;

	match_assert(THIS_FILE, 1657, scene_type>=0 && scene_type<NUMBER_OF_RENDER_SCENE_TYPES);
	match_assert(THIS_FILE, 1658, iterator);

	switch (scene_type)
	{
	case 0:
		count = render_lod_visible_models_iterate(scene_type, iterator);
		break;
	case 1:
		count = render_lod_visible_lit_models_iterate(scene_type, iterator);
		break;
	case 2:
		count = render_lod_shadow_casting_models_iterate(scene_type, iterator);
		break;
	default:
		match_unreachable(THIS_FILE, 1675);
	}

	return count;
}

static long render_lod_visible_models_iterate(long scene_type, void (*iterator)(long, long))
{
	long count = 0;
	long rendered_model_index;

	for (rendered_model_index = 0; rendered_model_index < render_lod_globals.rendered_model_count; rendered_model_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(render_lod_globals.visible_rendered_models, rendered_model_index))
		{
			iterator(scene_type, rendered_model_index);
			count++;
		}
	}

	return count;
}

static long render_lod_visible_lit_models_iterate(long scene_type, void (*iterator)(long, long))
{
	long count = 0;
	long rendered_model_index;

	for (rendered_model_index = 0; rendered_model_index < render_lod_globals.rendered_model_count; rendered_model_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(render_lod_globals.visible_rendered_models, rendered_model_index)
			&& BIT_VECTOR_TEST_FLAG(render_lod_globals.lit_rendered_models, rendered_model_index))
		{
			iterator(scene_type, rendered_model_index);
			count++;
		}
	}

	return count;
}

static long render_lod_shadow_casting_models_iterate(long scene_type, void (*iterator)(long, long))
{
	long count = 0;
	long rendered_model_index;

	for (rendered_model_index = 0; rendered_model_index < render_lod_globals.rendered_model_count; rendered_model_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(render_lod_globals.lit_rendered_models, rendered_model_index))
		{
			s_rendered_model const *rendered_model = render_lod_get_rendered_model(rendered_model_index);

			if (!TEST_FLAG(rendered_model->header.flags, _render_lod_model_no_shadow_bit))
			{
				iterator(scene_type, rendered_model_index);
				count++;
			}
		}
	}

	return count;
}

static void render_lod_rendered_model_draw(long scene_type, long rendered_model_index)
{
	s_rendered_model const *rendered_model = render_lod_get_rendered_model(rendered_model_index);

	rasterizer_model_draw(&rendered_model->rasterizer_model, rendered_model->debug_object_index);
}

void render_lod_profile_display(char *buffer)
{
	match_assert(THIS_FILE, 1766, buffer);

	sprintf(
		buffer + strlen(buffer),
		"models=%3d/%3d verts=%4d/%3dkv mem=%4d/%3dkb gpu=%4d/%3dkb|n",
		render_lod_profile_globals.incoming_model_count,
		render_lod_profile_globals.adjusted_model_count,
		(long)render_lod_profile_globals.incoming_cost.GPU_frontend_cost / 1024,
		(long)render_lod_profile_globals.adjusted_cost.GPU_frontend_cost / 1024,
		render_lod_profile_globals.incoming_cost.CPU_memory_in_blocks * k_rasterizer_memory_block_size_in_bytes / 1024,
		render_lod_profile_globals.adjusted_cost.CPU_memory_in_blocks * k_rasterizer_memory_block_size_in_bytes / 1024,
		render_lod_profile_globals.incoming_cost.GPU_memory_in_blocks * k_rasterizer_memory_block_size_in_bytes / 1024,
		render_lod_profile_globals.adjusted_cost.GPU_memory_in_blocks * k_rasterizer_memory_block_size_in_bytes / 1024);
	sprintf(
		buffer + strlen(buffer),
		"models at each LOD=%3d/%3d/%3d/%3d/%3d/%3d|n",
		render_lod_profile_globals.incoming_level_of_detail_counts[0],
		render_lod_profile_globals.incoming_level_of_detail_counts[1],
		render_lod_profile_globals.incoming_level_of_detail_counts[2],
		render_lod_profile_globals.incoming_level_of_detail_counts[3],
		render_lod_profile_globals.incoming_level_of_detail_counts[4],
		render_lod_profile_globals.incoming_level_of_detail_counts[5]);
	sprintf(
		buffer + strlen(buffer),
		"..........adjusted=%3d/%3d/%3d/%3d/%3d/%3d|n",
		render_lod_profile_globals.adjusted_level_of_detail_counts[0],
		render_lod_profile_globals.adjusted_level_of_detail_counts[1],
		render_lod_profile_globals.adjusted_level_of_detail_counts[2],
		render_lod_profile_globals.adjusted_level_of_detail_counts[3],
		render_lod_profile_globals.adjusted_level_of_detail_counts[4],
		render_lod_profile_globals.adjusted_level_of_detail_counts[5]);
}

static void render_lod_profile_update(bool incoming, bool lit)
{
	if (!lit)
	{
		if (incoming)
		{
			long incoming_model_index;

			rasterizer_memory_add_cost(&render_lod_globals.cost, &render_lod_profile_globals.incoming_cost);

			for (incoming_model_index = 0; incoming_model_index < render_lod_globals.incoming_model_count; incoming_model_index++)
			{
				s_render_lod_incoming_model const *incoming_model = render_lod_get_incoming_model(incoming_model_index);
				long level_of_detail = incoming_model->header.level_of_detail;

				if (level_of_detail != NONE)
				{
					match_assert(THIS_FILE, 1821, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

					render_lod_profile_globals.incoming_level_of_detail_counts[level_of_detail]++;
					render_lod_profile_globals.incoming_model_count++;
				}
			}
		}
		else
		{
			long incoming_model_index;

			rasterizer_memory_add_cost(&render_lod_globals.cost, &render_lod_profile_globals.adjusted_cost);

			for (incoming_model_index = 0; incoming_model_index < render_lod_globals.incoming_model_count; incoming_model_index++)
			{
				s_render_lod_incoming_model const *incoming_model = render_lod_get_incoming_model(incoming_model_index);
				long level_of_detail = incoming_model->header.level_of_detail;

				if (level_of_detail != NONE)
				{
					match_assert(THIS_FILE, 1843, level_of_detail>=0 && level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);

					render_lod_profile_globals.adjusted_level_of_detail_counts[level_of_detail]++;
					render_lod_profile_globals.adjusted_model_count++;
				}
			}
		}
	}
}
