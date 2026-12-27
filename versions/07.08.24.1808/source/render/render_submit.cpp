/* ---------- headers */

#include <stddef.h>
#include <stdio.h>

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "decorators/decorators.h"
#include "effects/effects.h"
#include "effects/lens_flare_definitions.h"
#include "effects/light_volume_definitions.h"
#include "effects/particle_system.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_light_volumes.h"
#include "rasterizer/rasterizer_liquid.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"
#include "visibility/visibility_projections_and_volumes.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\render_submit.cpp"

enum
{
	k_maximum_lens_flares_per_object = 64,
	k_maximum_markers_per_attachment = k_maximum_lens_flares_per_object + 1
};

/* The layers of a shader that are not transparent. */
#define OPAQUE_LAYERS_MASK \
	(FLAG(_render_layer_texaccum) | FLAG(_render_layer_overlay) | FLAG(_render_layer_lightmap_indirect) | \
	FLAG(_render_layer_sh_prt) | FLAG(_render_layer_water_alpha) | FLAG(_render_layer_decal))

/* The layers of a shader that an active camouflage shows. */
#define ACTIVE_CAMO_LAYERS_MASK \
	(FLAG(_render_layer_texaccum) | FLAG(_render_layer_overlay) | FLAG(_render_layer_lightmap_indirect) | \
	FLAG(_render_layer_selfillumination) | FLAG(_render_layer_environment_map) | FLAG(_render_layer_fog) | FLAG(_render_layer_decal))

/* ---------- types */

/* The user data of a transparent node that draws a part with a shader. */
struct s_transparent_shader_user_data
{
	long shader_index;
	long user_data;
};

/* The user data of a transparent node that draws a hologram. */
struct s_hologram_group_user_data
{
	long model_group_index;
	long section_flags;
};

/* ---------- prototypes */

static void transparent_section_part_node_draw(byte *user_data);
static void render_submit_decorators(void);
static void render_submit_object_attachments(short collection_type, c_visibility_collection *collection);
static void render_submit_object_attachments_recurse(short collection_type, long object_index, unsigned long flags);
static void active_camo_group_render_callback_function(byte *user_data);
static void render_submit_hologram_groups(long section_flags);
static void hologram_group_render_callback_function(byte *user_data);

/* ---------- globals */

bool render_submit_opaque = true;
bool render_submit_transparent = true;
bool render_decorators = true;
bool render_debug_decorator_visibility = false;
bool render_debug_decorator_octree = false;
bool render_debug_decorator_group_visibility = false;
bool render_debug_decorators = false;
bool render_debug_single_shader = false;
bool render_debug_simple_shader = false;
bool render_submit_profile_enabled = false;

char const *render_scene_type_names[k_renders_submit_profile_type_count] =
{
	"VISIBLE",
	"LIT",
	"SHADOWING"
};

char const *geometry_type_names[k_render_submit_geometry_type_count] =
{
	"MODELS",
	"ENVIRONMENT",
	"INSTANCES",
	"TRANSPARENT",
	"PARTICLES",
	"SKY"
};

unsigned long g_render_submit_profile[k_renders_submit_profile_type_count][k_render_submit_geometry_type_count][k_render_submit_attribute_count];

/* ---------- code */

void render_submit_dynamic_geometry(
	short render_primitive_list_index,
	long shader_index,
	real screen_pixels,
	long level_of_detail_bias,
	long part_type,
	unsigned long layer_mask,
	unsigned long additional_layers,
	render_primitive_build_function build_func,
	render_primitive_render_function render_func,
	long user_data)
{
	if (render_primitive_list_index != NONE)
	{
		match_assert(THIS_FILE, 147, render_primitive_list_index>=0 && render_primitive_list_index<k_primitive_list_types_count);

		c_render_primitive_list *primitive_list = c_render_primitive_list::get_primitive_list_by_type(render_primitive_list_index);
		long level_of_detail_index;

		match_assert(THIS_FILE, 152, primitive_list!=NULL);

		static long debug_shader_index = shader_index;

		if (render_debug_single_shader)
		{
			level_of_detail_bias = 0;
			shader_index = debug_shader_index;
		}
		else if (render_debug_simple_shader)
		{
			s_game_globals_rasterizer_data const *data = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), rasterizer_data, 0, s_game_globals_rasterizer_data);
			match_assert(THIS_FILE, 164, data);

			level_of_detail_bias = 0;
			if (data->default_shader.index != NONE)
			{
				shader_index = data->default_shader.index;
			}
		}

		if (rasterizer_get_shader_level_of_detail(shader_index, screen_pixels, level_of_detail_bias, &level_of_detail_index))
		{
			primitive_list->add_primitive(shader_index, level_of_detail_index, part_type, layer_mask, additional_layers, build_func, render_func, user_data, 0);
		}
	}
}

void render_submit_create_visible_render_primitives(long render_pass)
{
	long section_flags = render_pass == _render_pass_all ? NONE :
		(render_pass == _render_pass_second ? FLAG(_render_visible_section_second_pass_bit) : FLAG(_render_visible_section_first_pass_bit));
	e_collection_type collection_type = render_section_visibility_get_collection()->get_collection_type();

	c_render_primitive_list::reset_primitive_list(collection_type);
	render_submit_object_attachments((short)collection_type, render_section_visibility_get_collection());
	render_section_visibility_create_section_render_primitives(collection_type, section_flags, k_render_visible_section_model_group_none);

	if (collection_type == _visibility_collection_type_camera)
	{
		if (!game_is_ui_shell())
		{
			effects_render(render.player_window_index);
			c_particle_system::submit_systems(false);
		}
		else
		{
			effects_ui_render(render.player_window_index);
		}

		render_submit_active_camo_groups(section_flags, false);
		render_submit_hologram_groups(section_flags);
		render_submit_decorators();
	}
}

void render_submit_profile_reset(void)
{
	csmemset(g_render_submit_profile, 0, sizeof(g_render_submit_profile));
}

void render_submit_profile_increment(short list_index, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 231, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 232, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 233, attribute>=0 && attribute<k_render_submit_attribute_count);

	g_render_submit_profile[list_index][geom_type][attribute] += 1;
}

void render_submit_profile_add(short list_index, long geom_type, long attribute, long amount)
{
	match_assert(THIS_FILE, 244, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 245, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 246, attribute>=0 && attribute<k_render_submit_attribute_count);
	match_assert(THIS_FILE, 247, amount>= 0);

	g_render_submit_profile[list_index][geom_type][attribute] += amount;
}

unsigned long render_submit_profile_get(short list_index, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 257, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 258, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 259, attribute>=0 && attribute<k_render_submit_attribute_count);

	return g_render_submit_profile[list_index][geom_type][attribute];
}

void render_submit_profile_render(void)
{
	char buffer[8192];
	unsigned long totals[k_render_submit_attribute_count] = { 0, 0, 0, 0 };

	if (render_submit_profile_enabled)
	{
#ifndef TAG_BUILD
		interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
#endif
		csstrnzcpy(buffer, "", sizeof(buffer));

		for (short list_index = 0; list_index < k_renders_submit_profile_type_count; list_index++)
		{
			csnzappendf(buffer, sizeof(buffer), "%s|n", render_scene_type_names[list_index]);
			csnzappendf(buffer, sizeof(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
			for (long geom_type = 0; geom_type < k_render_submit_geometry_type_count; geom_type++)
			{
				if (list_index > _render_submit_profile_type_visible && geom_type > _render_submit_geometry_type_instances)
				{
					continue;
				}

				csnzappendf(buffer, sizeof(buffer), "%12s ", geometry_type_names[geom_type]);
				for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
				{
					csnzappendf(buffer, sizeof(buffer), "% 8d", render_submit_profile_get(list_index, geom_type, attribute));
					totals[attribute] += render_submit_profile_get(list_index, geom_type, attribute);
				}
				csnzappendf(buffer, sizeof(buffer), "|n");
			}
			csnzappendf(buffer, sizeof(buffer), "|n");
		}

		csnzappendf(buffer, sizeof(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
		csnzappendf(buffer, sizeof(buffer), "%12s ", "TOTALS");
		for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
		{
			csnzappendf(buffer, sizeof(buffer), "% 8d", totals[attribute]);
		}
		csnzappendf(buffer, sizeof(buffer), "|n");

		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
	}
}

void render_submit_render_transparent(
	byte *user_data,
	render_primitive_build_function build_func,
	render_primitive_render_function render_func)
{
	s_transparent_shader_user_data const *data = (s_transparent_shader_user_data const *)user_data;
	s_rendered_geometry geometry;
	long pass_count = shader_get_pass_count(data->shader_index, 0, _render_layer_transparent);

	for (long pass_index = 0; pass_index < pass_count; pass_index++)
	{
		if (build_func(data->shader_index, 0, 0, _render_layer_transparent, pass_index, data->user_data, &geometry))
		{
			rasterizer_profile_begin_shader(data->shader_index);
			render_func(data->shader_index, 0, 0, _render_layer_transparent, pass_index, data->user_data, &geometry);
			rasterizer_profile_end_shader(data->shader_index);
		}
	}
}

void render_create_section_part_render_primitive(
	e_collection_type collection_type,
	long array_index,
	long part_index,
	byte screen_pixels_div_4,
	render_part_info *part_info,
	long effect_shader_index,
	bool model_group,
	unsigned long layer_mask,
	unsigned long additional_layers)
{
	s_render_visible_section *visible_section = render_visible_geometry_get_section((short)array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_FLAG(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);
	long user_data = (screen_pixels_div_4 << 24) | (array_index << 8) | part_index;
	real screen_pixels = render_submit_calculate_lod_screen_pixels(screen_pixels_div_4, part_info->lod_mipmap_magic_number);
	match_assert(THIS_FILE, 411, part);

	if (geometry_part_type_is_renderable(part->type) && part_info->shader_index != NONE)
	{
		long shader_index = effect_shader_index == NONE ? part_info->shader_index : effect_shader_index;
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		long level_of_detail_index;
		unsigned long available_layers = 0;

		rasterizer_get_shader_level_of_detail(shader_index, screen_pixels, shader->level_of_detail_bias, &level_of_detail_index);
		available_layers = shader_get_available_layers(shader_index, level_of_detail_index);

		if (effect_shader_index != NONE)
		{
			unsigned long part_layers = shader_get_available_layers(part_info->shader_index, level_of_detail_index);
			unsigned long effect_layers = shader_get_available_layers(effect_shader_index, 0);

			if (TEST_MASK(part_layers, FLAG(_render_layer_transparent) | FLAG(_render_layer_selfillumination)) &&
				!TEST_MASK(part_layers, FLAG(_render_layer_texaccum) | FLAG(_render_layer_lightmap_indirect)) &&
				TEST_FLAG(effect_layers, _render_layer_hologram))
			{
				return;
			}
		}

		if ((TEST_MASK(available_layers, ~FLAG(_render_layer_transparent)) || model_group) && render_submit_opaque)
		{
			bool lit = TEST_FLAG(visible_section->flags, _render_visible_section_lit_bit);
			bool shadowing = TEST_FLAG(visible_section->flags, _render_visible_section_shadow_casting_bit) &&
				collection_type != _visibility_collection_type_cinematic_shadow;

			if (lit && shadowing && collection_type != _visibility_collection_type_camera)
			{
				render_submit_dynamic_geometry(
					get_render_primitive_list_index(collection_type, false, true),
					shader_index,
					screen_pixels,
					shader->level_of_detail_bias,
					part->type,
					layer_mask,
					additional_layers,
					rasterizer_visible_section_part_build,
					rasterizer_visible_section_part_render,
					user_data);
			}

			render_submit_dynamic_geometry(
				get_render_primitive_list_index(collection_type, lit, shadowing),
				shader_index,
				screen_pixels,
				shader->level_of_detail_bias,
				part->type,
				layer_mask,
				additional_layers,
				rasterizer_visible_section_part_build,
				rasterizer_visible_section_part_render,
				user_data);
		}

		if (TEST_FLAG(available_layers, _render_layer_transparent) &&
			!model_group &&
			collection_type == _visibility_collection_type_camera &&
			render_submit_transparent)
		{
			s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

			if (node)
			{
				s_transparent_shader_user_data *data = (s_transparent_shader_user_data *)node->render_func_data;
				real_vector3d forward;

				vector_from_points3d(&global_window_parameters.camera.position, &part_info->position, &forward);
				data->shader_index = shader_index;
				data->user_data = user_data;
				node->sort_layer = calculate_transparent_sort_layer(TEST_FLAG(shader->flags, _shader_water_bit), TEST_FLAG(shader->flags, _shader_sort_first_bit));
				node->sort_order = 0;
				node->render_func = transparent_section_part_node_draw;
				node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward) - part_info->zsort_offset;
				node->centroid = part_info->position;
				node->has_sort_plane = part_info->sort_plane_valid;
				if (node->has_sort_plane)
				{
					node->sort_plane = part_info->sort_plane;
				}

				if (rasterizer_debug_options.karma_events_detailed)
				{
					csnzprintf(node->name, sizeof(node->name), "geometry %s", tag_name_strip_path(tag_get_name(shader_index)));
				}
			}
		}
	}
}

static void transparent_section_part_node_draw(byte *user_data)
{
	render_submit_render_transparent(user_data, rasterizer_visible_section_part_build, rasterizer_visible_section_part_render);
}

void render_submit_shader_and_part_to_primitive(
	short render_primitive_list_index,
	long shader_index,
	long part_type,
	real screen_pixels,
	render_primitive_build_function build_func,
	render_primitive_render_function render_func,
	void (*transparent_render_func)(byte *user_data),
	long part_index,
	long user_data,
	real_point3d const *position,
	real_plane3d const *plane)
{
	s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	match_assert(THIS_FILE, 529, shader);
	long level_of_detail_index;
	unsigned long available_layers = 0;

	rasterizer_get_shader_level_of_detail(shader_index, screen_pixels, shader->level_of_detail_bias, &level_of_detail_index);
	available_layers = shader_get_available_layers(shader_index, level_of_detail_index);

	if (TEST_MASK(available_layers, OPAQUE_LAYERS_MASK) && render_submit_opaque)
	{
		render_submit_dynamic_geometry(
			render_primitive_list_index,
			shader_index,
			screen_pixels,
			shader->level_of_detail_bias,
			part_type,
			0xFFFFFFFF,
			0,
			build_func,
			render_func,
			user_data);
	}

	if (TEST_FLAG(available_layers, _render_layer_transparent) &&
		render_primitive_list_index == _render_primitive_list_type_visible &&
		render_submit_transparent)
	{
		s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

		if (node)
		{
			s_transparent_shader_user_data *data = (s_transparent_shader_user_data *)node->render_func_data;
			real_vector3d forward;

			vector_from_points3d(&global_window_parameters.camera.position, position, &forward);
			data->shader_index = shader_index;
			data->user_data = user_data;
			node->sort_layer = calculate_transparent_sort_layer(TEST_FLAG(shader->flags, _shader_water_bit), TEST_FLAG(shader->flags, _shader_sort_first_bit));
			node->sort_order = 0;
			node->render_func = transparent_render_func;
			node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
			node->centroid = *position;

			if (rasterizer_debug_options.karma_events_detailed)
			{
				csnzprintf(node->name, sizeof(node->name), "geometry %s", tag_name_strip_path(tag_get_name(shader_index)));
			}
		}
	}
}

static void render_submit_decorators(void)
{
	render_primitive_build_function decorator_build_functions[k_number_of_decorator_types] =
	{
		rasterizer_decorator_model_build,
		rasterizer_decorator_decal_build,
		rasterizer_decorator_decal_build,
		rasterizer_decorator_sprite_build,
		rasterizer_decorator_sprite_build,
		rasterizer_decorator_sprite_build
	};
	render_primitive_render_function decorator_render_functions[k_number_of_decorator_types] =
	{
		rasterizer_decorator_model_render,
		rasterizer_decorator_decal_render,
		rasterizer_decorator_decal_render,
		rasterizer_decorator_screen_sprite_render,
		rasterizer_decorator_axis_sprite_render,
		rasterizer_decorator_cross_sprite_render
	};
	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();

	if (render_decorators && render.split_screen_lod.draw_decorators)
	{
		scenario *scenario = global_scenario_get();
#ifndef TAG_BUILD
		c_visibility_collection *visibility_collection = visibility_collection_get_global_camera_collection();
#endif
		match_assert(THIS_FILE, 623, &placement_definition);

		for (long visible_cell_index = 0; visible_cell_index < c_decorator_placement_definition::get_visible_cell_count(); visible_cell_index++)
		{
			s_decorator_render_data user_data;
			s_visible_cell const &visible_cell = c_decorator_placement_definition::get_visible_cell(visible_cell_index);
			c_decorator_cell_collection const &collection = placement_definition.get_decorator_collection(visible_cell.cell_index);

			user_data.visible_cell_index = visible_cell_index;
			match_assert(THIS_FILE, 632, &collection);

			for (long group_index = 0; group_index < collection.m_decorator_group_count; group_index++)
			{
				s_decorator_group const &decorator_group = placement_definition.get_decorator_group(group_index + collection.m_first_group_index);
				match_assert(THIS_FILE, 636, &decorator_group);
				c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(decorator_group.m_decorator_cache_block_index);

				if (decorator_group.decorator_set_index >= 0 && decorator_group.decorator_set_index < scenario->decorator_palette.count &&
					decorator_group.placement_count > 0 && match_assert_return(THIS_FILE, 642, &cache_block)->loaded_in_cache())
				{
					tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, decorator_group.decorator_set_index, tag_reference);

					if (reference->index != NONE)
					{
						c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);

						if (decorator_group.class_index >= 0 && decorator_group.class_index < decorator_set->get_class_count())
						{
							c_decorator_class_definition const &decorator_class = decorator_set->get_class(decorator_group.class_index);

							if (decorator_group.permutation_index >= 0 && decorator_group.permutation_index < decorator_class.get_permutation_count())
							{
								c_decorator_permutation_definition const &permutation = decorator_class.get_permutation(decorator_group.permutation_index);

								if (permutation.get_shader_index() >= 0 && permutation.get_shader_index() < decorator_set->get_shader_count())
								{
									long shader_index = decorator_set->get_shader_tag_index(permutation.get_shader_index());

									if (shader_index != NONE)
									{
										bool group_visible = true;
#ifndef TAG_BUILD
										real_point3d group_position;
										real radius;

										group_position = decompress_position(decorator_group.x, decorator_group.y, decorator_group.z);
										radius = (real)decorator_group.compressed_radius * (1.0f / 255.0f) * k_decorator_block_size;
										group_position.x += visible_cell.center.x - 0.5f * k_decorator_block_size;
										group_position.y += visible_cell.center.y - 0.5f * k_decorator_block_size;
										group_position.z += visible_cell.center.z - 0.5f * k_decorator_block_size;

										if (decorator_group.cluster_index != NONE && visibility_collection->get_cluster_visible(decorator_group.cluster_index))
										{
											bool fully_contained = false;
											long region_cluster_index = visibility_collection->get_region_cluster_index_from_cluster_index(decorator_group.cluster_index);

											match_assert(THIS_FILE, 677, region_cluster_index!=NONE);

											group_visible = visibility_region_test_sphere(visibility_collection->get_region(), region_cluster_index, &group_position, radius, &fully_contained) &&
												distance3d(&render.camera.position, &group_position) - radius < permutation.get_world_fade_end_distance();
										}
										else
										{
											group_visible = false;
										}

										if (render_debug_decorator_group_visibility)
										{
											real_point3d text_position = group_position;
											char string[256];
											real_argb_color const *color = global_real_argb_white;

											sprintf_s(string, sizeof(string), "%d", decorator_group.cluster_index);
											text_position.z += radius * 0.5f;
											if (!group_visible)
											{
												color = global_real_argb_red;
											}
											render_debug_sphere(true, &group_position, radius, color);
											render_debug_string_at_point(&text_position, string, color);
										}
#endif

										if (group_visible)
										{
											user_data.group_index = group_index + collection.m_first_group_index;
											user_data.fade_distance = permutation.get_fade_distance();
											render_submit_dynamic_geometry(
												get_render_primitive_list_index(_visibility_collection_type_camera, false, false),
												shader_index,
												10000.0f,
												0,
												NONE,
												0xFFFFFFFF,
												0,
												decorator_build_functions[decorator_class.get_type()],
												decorator_render_functions[decorator_class.get_type()],
												user_data.value);
										}
									}
								}
							}
						}
					}
				}
			}
		}

		if (render_debug_decorator_visibility)
		{
			placement_definition.debug_draw_visible_cells();
		}
		if (render_debug_decorator_octree)
		{
			placement_definition.debug_draw_octree();
		}
		if (render_debug_decorators)
		{
			placement_definition.debug_draw_visible_placements();
		}
	}
}

void render_submit_lens_flares_and_light_volumes(short collection_type, long object_index)
{
	if (collection_type == _visibility_collection_type_camera)
	{
		object_datum *object = object_get(object_index);
		object_definition const *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 750, object_definition);
		long lens_flare_marker_index = 0;

		for (long attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
		{
			object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 756, object_definition)->object.attachments, attachment_index, object_attachment_definition);

			if ((attachment->type.group_tag == LENS_FLARE_DEFINITION_TAG ||
				attachment->type.group_tag == LIGHT_VOLUME_DEFINITION_TAG ||
				attachment->type.group_tag == LIQUID_DEFINITION_TAG) &&
				attachment->type.index != NONE)
			{
				object_marker markers[k_maximum_markers_per_attachment];
				long object_marker_count = object_get_markers_by_string_id(object_index, attachment->marker_name, markers, NUMBEROF(markers));
				real primary_scale = attachment_get_primary_scale(object_index, attachment_index);
				real_rgb_color attachment_color = *global_real_rgb_white;

				if (attachment->change_color_reference)
				{
					object_get_change_color(object_index, attachment->change_color_reference, &attachment_color);
				}

				for (long marker_index = 0; marker_index < object_marker_count; marker_index++)
				{
					object_marker const *marker = &markers[marker_index];

					if (attachment->type.group_tag == LENS_FLARE_DEFINITION_TAG)
					{
						if (lens_flare_marker_index < k_maximum_lens_flares_per_object)
						{
							s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, attachment->type.index);
							real lens_flare_scale = 1.0f;

							if (TEST_FLAG(lens_flare->flags, _lens_flare_scale_by_marker_bit))
							{
								lens_flare_scale = marker->matrix.scale;
							}

							rasterizer_lens_flare_submit(
								attachment->type.index,
								render_object_is_first_person(object_index),
								_rasterizer_occlusion_attachment_type_object,
								DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index),
								lens_flare_marker_index,
								&marker->matrix.position,
								&marker->matrix.forward,
								&attachment_color,
								1.0f,
								primary_scale,
								lens_flare_scale);
							lens_flare_marker_index++;
						}
						else
						{
							static bool warned = false;

							if (!warned)
							{
								error(_error_silent, "### WARNING object '%s' has too many lens flares (MAX= %d)", tag_get_name(object->definition_index), k_maximum_lens_flares_per_object);
								warned = true;
							}
							break;
						}
					}
					else if (attachment->type.group_tag == LIGHT_VOLUME_DEFINITION_TAG)
					{
						s_light_volume_definition const *light_volume = (s_light_volume_definition const *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, attachment->type.index);
						real scale = 1.0f;

						if (light_volume->volumes.count > 0)
						{
							s_light_volume const *volume = TAG_BLOCK_GET_ELEMENT(&light_volume->volumes, 0, s_light_volume);

							if (TEST_FLAG(volume->flags, _light_volume_scaled_by_marker_bit))
							{
								scale = marker->matrix.scale;
							}
						}

						render_submit_light_volume(
							object_index,
							attachment->type.index,
							&marker->matrix.position,
							&marker->matrix.forward,
							&marker->matrix.up,
							scale,
							primary_scale,
							&attachment_color);
					}
					else if (attachment->type.group_tag == LIQUID_DEFINITION_TAG)
					{
						render_submit_liquid(
							false,
							object_index,
							attachment->type.index,
							NONE,
							&marker->matrix.position,
							NULL,
							&marker->matrix.forward,
							&marker->matrix.up,
							1.0f);
					}
				}
			}
		}
	}
}

static void render_submit_object_attachments(short collection_type, c_visibility_collection *collection)
{
	for (long index = 0; index < collection->get_objects()->get_count(); index++)
	{
		long object_index = collection->get_objects()->get_item((short)index);
		unsigned long flags = collection->get_objects()->get_flags((short)index);

		render_submit_object_attachments_recurse(collection_type, object_index, flags);
	}
}

static void render_submit_object_attachments_recurse(short collection_type, long object_index, unsigned long flags)
{
	object_datum *object = object_get(object_index);

	widgets_submit(collection_type, object_index, flags);
	render_submit_lens_flares_and_light_volumes(collection_type, object_index);

	if (object->object.first_child_object_index != NONE)
	{
		render_submit_object_attachments_recurse(collection_type, object->object.first_child_object_index, flags);
	}
	if (object->object.next_object_index != NONE)
	{
		render_submit_object_attachments_recurse(collection_type, object->object.next_object_index, flags);
	}
}

void render_submit_active_camo_groups(long section_flags, bool first_person)
{
	long active_camo_group_count = 0;
	unsigned long model_group_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_model_groups)];
	long model_group_count = render_section_visibility_get_model_group_count();

	csmemset(model_group_bit_vector, 0, sizeof(model_group_bit_vector));

	for (long model_group_index = 0; model_group_index < model_group_count; model_group_index++)
	{
		if (render_section_visibility_get_model_group_type(model_group_index) == _model_group_type_active_camouflage &&
			!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1134, model_group_bit_vector), model_group_index))
		{
			if (first_person != render_section_visibility_model_group_is_first_person(model_group_index))
			{
				continue;
			}

			s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

			if (node)
			{
				char model_group_indices[k_maximum_model_groups];
				unsigned long model_group_index_count = 0;
				real group_zsort_key = 0.0f;
				real_point3d group_centroid = { 0.0f, 0.0f, 0.0f };
				real_rectangle3d group_centroid_extents;
				real_rectangle2d group_screen_extents;
				long other_model_group_index;
				long index;

				node->sort_layer = _transparent_sort_layer_default;
				node->sort_order = 0;
				node->render_func = active_camo_group_render_callback_function;

				model_group_indices[model_group_index_count++] = (char)model_group_index;
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1160, model_group_bit_vector), model_group_index, true);

				render_section_visibility_get_model_group_info(model_group_index, &group_zsort_key, &group_centroid, &group_screen_extents);
				group_centroid_extents.x0 = group_centroid_extents.x1 = group_centroid.x;
				group_centroid_extents.y0 = group_centroid_extents.y1 = group_centroid.y;
				group_centroid_extents.z0 = group_centroid_extents.z1 = group_centroid.z;

				/* Those that do not overlap on the screen are drawn together. */
				for (other_model_group_index = 0; other_model_group_index < model_group_count; other_model_group_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1178, model_group_bit_vector), other_model_group_index))
					{
						real zsort_key_to_add;
						real_point3d centroid_to_add;
						real_rectangle2d screen_extents_to_add;
						bool overlaps = false;

						render_section_visibility_get_model_group_info(other_model_group_index, &zsort_key_to_add, &centroid_to_add, &screen_extents_to_add);

						for (index = 0; index < (long)model_group_index_count; index++)
						{
							real_rectangle2d screen_extents;

							render_section_visibility_get_model_group_info(model_group_indices[index], NULL, NULL, &screen_extents);
							if (screen_extents.x0 < screen_extents_to_add.x1 &&
								screen_extents.y0 < screen_extents_to_add.y1 &&
								screen_extents.x1 > screen_extents_to_add.x0 &&
								screen_extents.y1 > screen_extents_to_add.y0)
							{
								overlaps = true;
								break;
							}
						}

						if (!overlaps)
						{
							match_assert(THIS_FILE, 1214, model_group_index_count<NUMBEROF(model_group_indices));

							model_group_indices[model_group_index_count++] = (char)other_model_group_index;
							BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1216, model_group_bit_vector), other_model_group_index, true);

							group_centroid_extents.x0 = MIN(centroid_to_add.x, group_centroid_extents.x0);
							group_centroid_extents.y0 = MIN(centroid_to_add.y, group_centroid_extents.y0);
							group_centroid_extents.z0 = MIN(centroid_to_add.z, group_centroid_extents.z0);
							group_centroid_extents.x1 = MAX(centroid_to_add.x, group_centroid_extents.x1);
							group_centroid_extents.y1 = MAX(centroid_to_add.y, group_centroid_extents.y1);
							group_centroid_extents.z1 = MAX(centroid_to_add.z, group_centroid_extents.z1);
							if (zsort_key_to_add < group_zsort_key)
							{
								group_zsort_key = zsort_key_to_add;
							}
						}
					}
				}

				node->render_func_data[0] = (byte)model_group_index_count;
				csmemcpy(&node->render_func_data[1], model_group_indices, model_group_index_count);
				node->z_sort = -group_zsort_key;
				node->centroid.x = (group_centroid_extents.x1 + group_centroid_extents.x0) * 0.5f;
				node->centroid.y = (group_centroid_extents.y1 + group_centroid_extents.y0) * 0.5f;
				node->centroid.z = (group_centroid_extents.z1 + group_centroid_extents.z0) * 0.5f;
				active_camo_group_count++;

				if (false)
				{
					char s[512];

					csnzprintf(s, sizeof(s), "group %d: (", active_camo_group_count - 1);
					for (index = 0; index < (long)model_group_index_count; index++)
					{
						char s1[8];

						csnzprintf(s1, sizeof(s1), "%s%d", index == 0 ? "" : ",", model_group_indices[index]);
						strncat_s(s, sizeof(s), s1, sizeof(s));
					}
					strncat_s(s, sizeof(s), ")", sizeof(s));
					render_debug_string_at_point(&node->centroid, s, global_real_argb_red);
				}

				if (rasterizer_debug_options.karma_events_detailed)
				{
					csnzprintf(node->name, sizeof(node->name), "active camo group #%d", model_group_index);
				}
			}
		}
	}
}

static void active_camo_group_render_callback_function(byte *user_data)
{
	long model_group_index_count = user_data[0];
	long model_group_index_index;
	unsigned long layer_mask = 0;
	unsigned long additional_layers = 0;
	unsigned long transparent_layer_mask = 0;
	unsigned long transparent_additional_layers = 0;

	transparent_layer_mask |= FLAG(_render_layer_transparent);
	transparent_additional_layers |= FLAG(_render_layer_active_camo);
	layer_mask = transparent_layer_mask;
	additional_layers = transparent_additional_layers;
	layer_mask |= ACTIVE_CAMO_LAYERS_MASK;
	if (render.fog.patchy_fog_definition_index != NONE && !render.fog.patchy_fog_sort_behind_transparents &&
		MAX(render.fog.patchy_min_density, render.fog.patchy_max_density) > 0.0f)
	{
		additional_layers |= FLAG(_render_layer_active_camo_stencil_modulate);
	}

	global_rasterizer_state.rendering_active_camo = true;
	c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_visible)->add_marker();
	global_d3d_device->StretchRect(global_d3d_surface_render_primary, NULL, rasterizer_target_get_d3d_surface(_rasterizer_target_active_camo), NULL, D3DTEXF_LINEAR);

	for (model_group_index_index = 0; model_group_index_index < model_group_index_count; model_group_index_index++)
	{
		long model_group_index = user_data[model_group_index_index + 1];

		match_assert(THIS_FILE, 1007, model_group_index>=0 && model_group_index<render_section_visibility_get_model_group_count());
		match_assert(THIS_FILE, 1008, model_group_index!=(long)k_render_visible_section_model_group_none);

		render_section_visibility_create_group_render_primitives(
			_visibility_collection_type_camera,
			NONE,
			model_group_index,
			layer_mask,
			additional_layers,
			transparent_layer_mask,
			transparent_additional_layers,
			false);
	}

	if (global_rasterizer_state.first_person)
	{
		g_rasterizer_stencil_in_use = false;
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_sky);
		g_rasterizer_stencil_in_use = true;
	}
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_environment_map);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_decal);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfillumination);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_overlay);
	if (global_rasterizer_state.first_person)
	{
		g_rasterizer_stencil_in_use = false;
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		g_rasterizer_stencil_in_use = true;
	}
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_fog);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_active_camo);
	if (render.fog.patchy_fog_definition_index != NONE && !render.fog.patchy_fog_sort_behind_transparents &&
		MAX(render.fog.patchy_min_density, render.fog.patchy_max_density) > 0.0f)
	{
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_active_camo_stencil_modulate);
	}
	if (false)
	{
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfibloomination);
	}
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_transparent);

	c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_visible)->clear_marker();
	global_rasterizer_state.rendering_active_camo = false;
}

static void render_submit_hologram_groups(long section_flags)
{
	long model_group_count = render_section_visibility_get_model_group_count();

	for (long group_index = 0; group_index < model_group_count; group_index++)
	{
		if (render_section_visibility_get_model_group_type(group_index) == _model_group_type_hologram)
		{
			s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

			if (node)
			{
				s_hologram_group_user_data *data = (s_hologram_group_user_data *)node->render_func_data;

				node->sort_layer = _transparent_sort_layer_default;
				node->sort_order = 0;
				node->render_func = hologram_group_render_callback_function;
				render_section_visibility_get_model_group_info(group_index, &node->z_sort, &node->centroid, NULL);
				data->model_group_index = group_index;
				data->section_flags = section_flags;
				node->z_sort = -node->z_sort;

				if (rasterizer_debug_options.karma_events_detailed)
				{
					csnzprintf(node->name, sizeof(node->name), "hologram group #%d", group_index);
				}
			}
		}
	}
}

static void hologram_group_render_callback_function(byte *user_data)
{
	s_hologram_group_user_data const *group_data = (s_hologram_group_user_data const *)user_data;
	long model_group_index = group_data->model_group_index;
	unsigned long flags = group_data->section_flags;

	flags |= ~(FLAG(_render_visible_section_second_pass_bit) | FLAG(_render_visible_section_first_pass_bit));

	c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_visible)->add_marker();
	global_d3d_device->StretchRect(rasterizer_get_target_surface((short)global_rasterizer_state.rasterizer_target, 0), NULL, rasterizer_target_get_d3d_surface(_rasterizer_target_active_camo), NULL, D3DTEXF_LINEAR);
	render_section_visibility_create_group_render_primitives(
		_visibility_collection_type_camera,
		flags,
		model_group_index,
		0xFFFFFFFF,
		0,
		0xFFFFFFFF,
		0,
		true);

	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_texaccum);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_environment_map);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfillumination);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_overlay);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_fog);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_transparent);
	render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_hologram);

	c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_visible)->clear_marker();
}

void render_submit_light_volume(
	long object_index,
	long definition_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up,
	real scale,
	real intensity,
	real_rgb_color const *color)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		s_light_volume_render_func_data *data = (s_light_volume_render_func_data *)node->render_func_data;
		real_vector3d eye_to_node;

		data->object_index = object_index;
		data->definition_index = definition_index;
		data->position = *position;
		data->direction = *forward;
		data->up = *up;
		data->scale = scale;
		data->brightness = intensity;
		data->color = *color;

		vector_from_points3d(&render.camera.position, position, &eye_to_node);
		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = rasterizer_light_volume_draw;
		node->z_sort = -dot_product3d(&render.camera.forward, &eye_to_node);
		node->centroid = *position;

		if (rasterizer_debug_options.karma_events_detailed)
		{
			csnzprintf(node->name, sizeof(node->name), "light volume");
		}
	}
}

void render_submit_liquid(
	bool first_person,
	long object_index,
	long liquid_definition_index,
	long liquid_index,
	real_point3d const *position,
	real_point3d const *target,
	real_vector3d const *forward,
	real_vector3d const *up,
	real scale)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		s_liquid_render_data *data = (s_liquid_render_data *)node->render_func_data;
		real_vector3d eye_to_node;

		data->low_detail = first_person;
		data->object_index = object_index;
		data->definition_index = liquid_definition_index;
		data->liquid_index = liquid_index;
		data->origin = *position;

		real_point3d const *target_position = target ? target : position;

		data->destination = *target_position;
		data->direction = *forward;
		data->up = *up;
		data->alpha = PIN((long)(scale * 256.0f), 0, UNSIGNED_CHAR_MAX);

		vector_from_points3d(&render.camera.position, position, &eye_to_node);
		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = rasterizer_liquid_draw;
		node->z_sort = -dot_product3d(&render.camera.forward, &eye_to_node);
		node->centroid = *position;

		if (rasterizer_debug_options.karma_events_detailed)
		{
			csnzprintf(node->name, sizeof(node->name), "liquid");
		}
	}
}
