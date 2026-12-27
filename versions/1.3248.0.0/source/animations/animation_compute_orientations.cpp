#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#include "cseries/debug_memory.h"
#include "cseries/track_memory.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

#include <xmmintrin.h>
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_compute_orientations.cpp"

enum
{
	CACHE_LINE_SIZE = 32,
	MAXIMUM_PREFETCH_SIZE = 1024
};

/* ---------- prototypes */

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

/* The object-space correction pass calls the shared 255-node bitset setter. */
template<> void c_static_flags<k_max_nodes_per_animation>::set(long index, bool value);

static void internal_compute_node_orientations(c_model_animation_graph const *graph, c_model_animation const *animation, c_animation_data const *animation_data, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate, bool dual_frame, real dual_frame_time, real dual_blend_rate);
static void internal_compute_node_orientations_using_codec(real_orientation *correction_orientations);
static bool build_object_space_correction_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_inheritence const *node_remap_data, long destination_node_count, real_orientation *orientation_list, real_orientation *correction_orientations);
static __forceinline bool remap_node_node_orientation_index(long node_index, long *remapped_node_index);
template<long BLEND_METHOD>
static void internal_setup_remapping_template_param(real_orientation *correction_orientations);
template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK, bool DUAL_FRAME>
static void compute_node_orientations_template(real_orientation *correction_orientations);
template<long BLEND_METHOD>
static __forceinline void blend_rotation_into_output_buffer(real_orientation *output, long node_index, real_orientation *correction_orientations);
template<long BLEND_METHOD, bool SCALE_ROOT_TRANSLATION>
static __forceinline void blend_translation_into_output_buffer(real_orientation *output, long source_node_index, long node_index, real_orientation *correction_orientations);
template<long BLEND_METHOD>
static __forceinline void blend_scale_into_output_buffer(real_orientation *output, long node_index, real_orientation *correction_orientations);

template<> void c_static_flags<k_max_nodes_per_animation>::clear()
{
	memset(m_flags, 0, sizeof(m_flags));
}

/* ---------- globals */

static __declspec(thread) ORIENTATION_ALIGN real_orientation g_dual_orientation;
static __declspec(thread) ORIENTATION_ALIGN real_orientation g_orientation;

__declspec(thread) s_compute_node_orientation_settings g_settings;
__declspec(thread) s_compute_node_orientations_workspace g_workspace;

struct s_node_correction_masks
{
	c_static_flags<k_max_nodes_per_animation> *rotation;
	c_static_flags<k_max_nodes_per_animation> *translation;
	c_static_flags<k_max_nodes_per_animation> *scale;
};

static __declspec(thread) s_node_correction_masks g_correction_masks;

/* ---------- code */

static void ensure_correction_masks()
{
	s_node_correction_masks &masks = g_correction_masks;
	if (!masks.rotation)
	{
		masks.rotation = match_new(THIS_FILE, 53, c_static_flags<k_max_nodes_per_animation>);
	}
	if (!masks.translation)
	{
		masks.translation = match_new(THIS_FILE, 57, c_static_flags<k_max_nodes_per_animation>);
	}
	if (!masks.scale)
	{
		masks.scale = match_new(THIS_FILE, 61, c_static_flags<k_max_nodes_per_animation>);
	}
}

static c_static_flags<k_max_nodes_per_animation> *get_correction_rotation_flags()
{
	c_static_flags<k_max_nodes_per_animation> *flags = g_correction_masks.rotation;
	match_assert(THIS_FILE, 89, flags);

	return flags;
}

static c_static_flags<k_max_nodes_per_animation> *get_correction_translation_flags()
{
	c_static_flags<k_max_nodes_per_animation> *flags = g_correction_masks.translation;
	match_assert(THIS_FILE, 95, flags);

	return flags;
}

static c_static_flags<k_max_nodes_per_animation> *get_correction_scale_flags()
{
	c_static_flags<k_max_nodes_per_animation> *flags = g_correction_masks.scale;
	match_assert(THIS_FILE, 101, flags);

	return flags;
}

static __forceinline bool remap_node_node_orientation_index(long node_index, long *remapped_node_index)
{
	unsigned long const *node_remap_flags = (unsigned long const *)tag_block_get_address(&g_settings.node_remap_data->node_remap_flags);
	short const *node_remap_table = (short const *)tag_block_get_address(&g_settings.node_remap_data->node_remap);
	bool result = false;

	if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 128, node_remap_flags), node_index))
	{
		match_assert(THIS_FILE, 130, node_remap_table);

		long destination_node_index = node_remap_table[node_index];
		if (destination_node_index >= 0 && destination_node_index < g_settings.total_destination_nodes)
		{
			*remapped_node_index = destination_node_index;
			result = true;
		}
	}

	return result;
}

void combine_node_flag_masks(c_static_flags<k_max_nodes_per_animation> const *node_process_mask_0, c_static_flags<k_max_nodes_per_animation> const *node_process_mask_1, c_static_flags<k_max_nodes_per_animation> *result)
{
	if (node_process_mask_0 && node_process_mask_1 && node_process_mask_0 != node_process_mask_1)
	{
		*result = *node_process_mask_0;
		result->and(node_process_mask_1);
	}
	else if (node_process_mask_0)
	{
		*result = *node_process_mask_0;
	}
	else if (node_process_mask_1)
	{
		*result = *node_process_mask_1;
	}
	else
	{
		match_assert(THIS_FILE, 1032, false);
	}
}

template<long BLEND_METHOD>
static __forceinline void blend_rotation_into_output_buffer(real_orientation *output, long node_index, real_orientation *correction_orientations)
{
	if (BLEND_METHOD == k_object_space_correction_blend)
	{
		if (get_correction_rotation_flags()->test(node_index))
		{
			match_assert(THIS_FILE, 158, correction_orientations);
			fast_quaternion_multiply(&correction_orientations[node_index].rotation, &g_workspace.output->rotation, &g_workspace.output->rotation);
		}
	}
	else if (BLEND_METHOD == k_weighted_overlay_blend)
	{
		/* interpolate from the identity rotation on the same side */
		real w_offset = 1.0f;
		*(unsigned long *)&w_offset = (*(unsigned long *)&g_orientation.rotation.w & 0x80000000) | *(unsigned long *)&w_offset;

		g_orientation.rotation.w -= w_offset;
		g_orientation.rotation.v.i *= g_settings.blend_weight;
		g_orientation.rotation.v.j *= g_settings.blend_weight;
		g_orientation.rotation.v.k *= g_settings.blend_weight;
		g_orientation.rotation.w *= g_settings.blend_weight;
		g_orientation.rotation.w += w_offset;

		fast_quaternion_multiply(&output->rotation, &g_orientation.rotation, &output->rotation);
	}
	else if (BLEND_METHOD == k_overlay_blend)
	{
		fast_quaternion_multiply(&output->rotation, &g_orientation.rotation, &output->rotation);
	}
	else if (BLEND_METHOD == k_interpolate_blend)
	{
		fast_quaternion_interpolate_and_normalize(&output->rotation, &g_orientation.rotation, g_settings.blend_weight, &output->rotation);
	}
}

template<long BLEND_METHOD, bool SCALE_ROOT_TRANSLATION>
static __forceinline void blend_translation_into_output_buffer(real_orientation *output, long source_node_index, long node_index, real_orientation *correction_orientations)
{
	if (BLEND_METHOD == k_object_space_correction_blend)
	{
		if (get_correction_translation_flags()->test(node_index))
		{
			match_assert(THIS_FILE, 207, correction_orientations);
			/* the original really adds all three to x */
			g_workspace.output->translation.x = g_workspace.output->translation.x + correction_orientations[node_index].translation.x;
			g_workspace.output->translation.x = g_workspace.output->translation.x + correction_orientations[node_index].translation.y;
			g_workspace.output->translation.x = g_workspace.output->translation.x + correction_orientations[node_index].translation.z;
		}
	}
	else
	{
		if (SCALE_ROOT_TRANSLATION)
		{
			if (source_node_index == 0)
			{
				g_orientation.translation.z = g_orientation.translation.z * g_settings.node_remap_data->z_scale;
			}
		}

		if (BLEND_METHOD == k_weighted_overlay_blend)
		{
			output->translation.x = g_settings.blend_weight * g_orientation.translation.x + output->translation.x;
			output->translation.y = g_settings.blend_weight * g_orientation.translation.y + output->translation.y;
			output->translation.z = g_settings.blend_weight * g_orientation.translation.z + output->translation.z;
		}
		else if (BLEND_METHOD == k_overlay_blend)
		{
			output->translation.x = output->translation.x + g_orientation.translation.x;
			output->translation.y = output->translation.y + g_orientation.translation.y;
			output->translation.z = output->translation.z + g_orientation.translation.z;
		}
		else if (BLEND_METHOD == k_interpolate_blend)
		{
			output->translation.x = (g_orientation.translation.x - output->translation.x) * g_settings.blend_weight + output->translation.x;
			output->translation.y = (g_orientation.translation.y - output->translation.y) * g_settings.blend_weight + output->translation.y;
			output->translation.z = (g_orientation.translation.z - output->translation.z) * g_settings.blend_weight + output->translation.z;
		}
	}
}

template<long BLEND_METHOD>
static __forceinline void blend_scale_into_output_buffer(real_orientation *output, long node_index, real_orientation *correction_orientations)
{
	if (BLEND_METHOD == k_object_space_correction_blend)
	{
		if (get_correction_scale_flags()->test(node_index))
		{
			match_assert(THIS_FILE, 267, correction_orientations);
			g_workspace.output->scale = g_workspace.output->scale * correction_orientations[node_index].scale;
		}
	}
	else if (BLEND_METHOD == k_weighted_overlay_blend)
	{
		real weighted_scale = 1.0f + (g_orientation.scale - 1.0f) * g_settings.blend_weight;
		output->scale = output->scale * weighted_scale;
	}
	else if (BLEND_METHOD == k_overlay_blend)
	{
		output->scale = output->scale * g_orientation.scale;
	}
	else if (BLEND_METHOD == k_interpolate_blend)
	{
		output->scale = (g_orientation.scale - output->scale) * g_settings.blend_weight + output->scale;
	}
}

template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK, bool DUAL_FRAME>
static void compute_node_orientations_template(real_orientation *correction_orientations)
{
	match_assert(THIS_FILE, 301, g_settings.animation);
	match_assert(THIS_FILE, 302, g_settings.data_header);
	match_assert(THIS_FILE, 303, g_settings.destination_orientation_list);
	match_assert(THIS_FILE, 304, g_settings.rotation_bit_flags);
	match_assert(THIS_FILE, 305, g_settings.translation_bit_flags);
	match_assert(THIS_FILE, 306, g_settings.scale_bit_flags);
	match_assert(THIS_FILE, 307, g_settings.animation->node_count>0 && g_settings.animation->node_count < k_max_nodes_per_animation);
	match_assert(THIS_FILE, 308, !DESTINATION_MASK || g_settings.destination_node_mask);
	match_assert(THIS_FILE, 310, g_settings.data_header->compression_type>=0 && g_settings.data_header->compression_type<k_total_animation_codecs);
	match_assert(THIS_FILE, 311, g_settings.decompressors.component[_orientation_component_rotation]);
	match_assert(THIS_FILE, 312, g_settings.decompressors.component[_orientation_component_translation]);
	match_assert(THIS_FILE, 313, g_settings.decompressors.component[_orientation_component_scale]);

	real_orientation *output = NULL;
	long source_node_index;
	byte const *bit_vector;
	long total_nodes_to_process = g_settings.total_source_nodes;

	g_workspace.rotation_node_index = 0;
	g_workspace.translation_node_index = 0;
	g_workspace.scale_node_index = 0;

	/* these blend g_orientation into the output, the others decompress straight into it */
	bool const blend_into_output = BLEND_METHOD == k_interpolate_blend || BLEND_METHOD == k_overlay_blend || BLEND_METHOD == k_weighted_overlay_blend;

	if (blend_into_output)
	{
		output = g_settings.destination_orientation_list;
		g_workspace.output = &g_orientation;
	}
	else
	{
		g_workspace.output = &g_settings.destination_orientation_list[0];
	}

	bit_vector = (byte const *)g_settings.rotation_bit_flags;
	source_node_index = 0;
	while (source_node_index < total_nodes_to_process)
	{
		long flags = *bit_vector++;
		if (flags == 0)
		{
			source_node_index += CHAR_BITS;
			if (REMAP_NODES == k_no_remapping)
			{
				if (blend_into_output)
				{
					output += CHAR_BITS;
				}
				else
				{
					g_workspace.output += CHAR_BITS;
				}
			}
		}
		else
		{
			long last_node_index = MIN(source_node_index + CHAR_BITS, total_nodes_to_process);
			for (; source_node_index < last_node_index; source_node_index++)
			{
				if (flags & 1)
				{
					bool process_node = true;
					long destination_node_index = source_node_index;

					if (REMAP_NODES != k_no_remapping)
					{
						process_node = remap_node_node_orientation_index(source_node_index, &destination_node_index);
						if (DESTINATION_MASK)
						{
							process_node = process_node && g_settings.destination_node_mask->test(destination_node_index);
						}
					}
					else if (DESTINATION_MASK)
					{
						process_node = g_settings.destination_node_mask->test(destination_node_index);
					}

					if (process_node)
					{
						if (REMAP_NODES != k_no_remapping)
						{
							if (blend_into_output)
							{
								output = &g_settings.destination_orientation_list[destination_node_index];
							}
							else
							{
								g_workspace.output = &g_settings.destination_orientation_list[destination_node_index];
							}
						}

						g_settings.decompressors.component[_orientation_component_rotation]();

						if (DUAL_FRAME)
						{
							long saved_frame_index_a = g_settings.frame_index_a;
							long saved_frame_index_b = g_settings.frame_index_b;
							real saved_subframe_time = g_settings.subframe_time;

							g_settings.frame_index_a = g_settings.dual_frame_index_a;
							g_settings.frame_index_b = g_settings.dual_frame_index_b;
							g_settings.subframe_time = g_settings.dual_subframe_time;
							g_workspace.output = &g_dual_orientation;

							g_settings.decompressors.component[_orientation_component_rotation]();

							fast_quaternion_interpolate_and_normalize(&g_orientation.rotation, &g_dual_orientation.rotation, g_settings.dual_blend_rate, &g_orientation.rotation);
							blend_rotation_into_output_buffer<BLEND_METHOD>(output, destination_node_index, correction_orientations);

							g_settings.frame_index_a = saved_frame_index_a;
							g_settings.frame_index_b = saved_frame_index_b;
							g_settings.subframe_time = saved_subframe_time;
							g_workspace.output = &g_orientation;
						}
						else if constexpr (BLEND_METHOD != k_no_blend)
						{
							blend_rotation_into_output_buffer<BLEND_METHOD>(output, destination_node_index, correction_orientations);
						}
					}

					g_workspace.rotation_node_index++;
				}

				if (REMAP_NODES == k_no_remapping)
				{
					if (blend_into_output)
					{
						output++;
					}
					else
					{
						g_workspace.output++;
					}
				}

				flags >>= 1;
			}
		}
	}

	if (REMAP_NODES == k_remap_nodes_root_translation_and_scale_only)
	{
		total_nodes_to_process = MIN(total_nodes_to_process, 1);
	}

	if (blend_into_output)
	{
		output = g_settings.destination_orientation_list;
		g_workspace.output = &g_orientation;
	}
	else
	{
		g_workspace.output = &g_settings.destination_orientation_list[0];
	}

	bit_vector = (byte const *)g_settings.translation_bit_flags;
	source_node_index = 0;
	while (source_node_index < total_nodes_to_process)
	{
		long flags = *bit_vector++;
		if (flags == 0)
		{
			source_node_index += CHAR_BITS;
			if (REMAP_NODES == k_no_remapping)
			{
				if (blend_into_output)
				{
					output += CHAR_BITS;
				}
				else
				{
					g_workspace.output += CHAR_BITS;
				}
			}
		}
		else
		{
			long last_node_index = MIN(source_node_index + CHAR_BITS, total_nodes_to_process);
			for (; source_node_index < last_node_index; source_node_index++)
			{
				if (flags & 1)
				{
					bool process_node = true;
					long destination_node_index = source_node_index;

					if (REMAP_NODES != k_no_remapping)
					{
						process_node = remap_node_node_orientation_index(source_node_index, &destination_node_index);
						if (DESTINATION_MASK)
						{
							process_node = process_node && g_settings.destination_node_mask->test(destination_node_index);
						}
					}
					else if (DESTINATION_MASK)
					{
						process_node = g_settings.destination_node_mask->test(destination_node_index);
					}

					if (process_node)
					{
						if (REMAP_NODES != k_no_remapping)
						{
							if (blend_into_output)
							{
								output = &g_settings.destination_orientation_list[destination_node_index];
							}
							else
							{
								g_workspace.output = &g_settings.destination_orientation_list[destination_node_index];
							}
						}

						g_settings.decompressors.component[_orientation_component_translation]();

						if (DUAL_FRAME)
						{
							long saved_frame_index_a = g_settings.frame_index_a;
							long saved_frame_index_b = g_settings.frame_index_b;
							real saved_subframe_time = g_settings.subframe_time;

							g_settings.frame_index_a = g_settings.dual_frame_index_a;
							g_settings.frame_index_b = g_settings.dual_frame_index_b;
							g_settings.subframe_time = g_settings.dual_subframe_time;
							g_workspace.output = &g_dual_orientation;

							g_settings.decompressors.component[_orientation_component_translation]();

							g_orientation.translation.x = (g_dual_orientation.translation.x - g_orientation.translation.x) * g_settings.dual_blend_rate + g_orientation.translation.x;
							g_orientation.translation.y = (g_dual_orientation.translation.y - g_orientation.translation.y) * g_settings.dual_blend_rate + g_orientation.translation.y;
							g_orientation.translation.z = (g_dual_orientation.translation.z - g_orientation.translation.z) * g_settings.dual_blend_rate + g_orientation.translation.z;
							blend_translation_into_output_buffer<BLEND_METHOD, REMAP_NODES != k_no_remapping>(output, source_node_index, destination_node_index, correction_orientations);

							g_settings.frame_index_a = saved_frame_index_a;
							g_settings.frame_index_b = saved_frame_index_b;
							g_settings.subframe_time = saved_subframe_time;
							g_workspace.output = &g_orientation;
						}
						else if (BLEND_METHOD != k_no_blend)
						{
							blend_translation_into_output_buffer<BLEND_METHOD, REMAP_NODES != k_no_remapping>(output, source_node_index, destination_node_index, correction_orientations);
						}
					}

					g_workspace.translation_node_index++;
				}

				if (REMAP_NODES == k_no_remapping)
				{
					if (blend_into_output)
					{
						output++;
					}
					else
					{
						g_workspace.output++;
					}
				}

				flags >>= 1;
			}
		}
	}

	if (blend_into_output)
	{
		output = g_settings.destination_orientation_list;
		g_workspace.output = &g_orientation;
	}
	else
	{
		g_workspace.output = &g_settings.destination_orientation_list[0];
	}

	bit_vector = (byte const *)g_settings.scale_bit_flags;
	source_node_index = 0;
	while (source_node_index < total_nodes_to_process)
	{
		long flags = *bit_vector++;
		if (flags == 0)
		{
			source_node_index += CHAR_BITS;
			if (REMAP_NODES == k_no_remapping)
			{
				if (blend_into_output)
				{
					output += CHAR_BITS;
				}
				else
				{
					g_workspace.output += CHAR_BITS;
				}
			}
		}
		else
		{
			long last_node_index = MIN(source_node_index + CHAR_BITS, total_nodes_to_process);
			for (; source_node_index < last_node_index; source_node_index++)
			{
				if (flags & 1)
				{
					bool process_node = true;
					long destination_node_index = source_node_index;

					if (REMAP_NODES != k_no_remapping)
					{
						process_node = remap_node_node_orientation_index(source_node_index, &destination_node_index);
						if (DESTINATION_MASK)
						{
							process_node = process_node && g_settings.destination_node_mask->test(destination_node_index);
						}
					}
					else if (DESTINATION_MASK)
					{
						process_node = g_settings.destination_node_mask->test(destination_node_index);
					}

					if (process_node)
					{
						if (REMAP_NODES != k_no_remapping)
						{
							if (blend_into_output)
							{
								output = &g_settings.destination_orientation_list[destination_node_index];
							}
							else
							{
								g_workspace.output = &g_settings.destination_orientation_list[destination_node_index];
							}
						}

						g_settings.decompressors.component[_orientation_component_scale]();

						if (DUAL_FRAME)
						{
							long saved_frame_index_a = g_settings.frame_index_a;
							long saved_frame_index_b = g_settings.frame_index_b;
							real saved_subframe_time = g_settings.subframe_time;

							g_settings.frame_index_a = g_settings.dual_frame_index_a;
							g_settings.frame_index_b = g_settings.dual_frame_index_b;
							g_settings.subframe_time = g_settings.dual_subframe_time;
							g_workspace.output = &g_dual_orientation;

							g_settings.decompressors.component[_orientation_component_scale]();

							g_orientation.scale = (g_dual_orientation.scale - g_orientation.scale) * g_settings.dual_blend_rate + g_orientation.scale;
							blend_scale_into_output_buffer<BLEND_METHOD>(output, destination_node_index, correction_orientations);

							g_settings.frame_index_a = saved_frame_index_a;
							g_settings.frame_index_b = saved_frame_index_b;
							g_settings.subframe_time = saved_subframe_time;
							g_workspace.output = &g_orientation;
						}
						else if constexpr (BLEND_METHOD != k_no_blend)
						{
							blend_scale_into_output_buffer<BLEND_METHOD>(output, destination_node_index, correction_orientations);
						}
					}

					g_workspace.scale_node_index++;
				}

				if (REMAP_NODES == k_no_remapping)
				{
					if (blend_into_output)
					{
						output++;
					}
					else
					{
						g_workspace.output++;
					}
				}

				flags >>= 1;
			}
		}
	}
}

template<long BLEND_METHOD, long REMAP_NODES, bool DESTINATION_MASK>
static void internal_setup_subframe_accurate_template_param(real_orientation *correction_orientations)
{
	if (g_settings.dual_frame)
	{
		match_assert(THIS_FILE, 744, BLEND_METHOD == k_overlay_blend || BLEND_METHOD == k_weighted_overlay_blend);

		compute_node_orientations_template<BLEND_METHOD, REMAP_NODES, DESTINATION_MASK, true>(correction_orientations);
	}
	else
	{
		compute_node_orientations_template<BLEND_METHOD, REMAP_NODES, DESTINATION_MASK, false>(correction_orientations);
	}
}

template<long BLEND_METHOD, long REMAP_NODES>
static void internal_setup_destination_mask_template_param(real_orientation *correction_orientations)
{
	if (g_settings.destination_node_mask != NULL)
	{
		internal_setup_subframe_accurate_template_param<BLEND_METHOD, REMAP_NODES, true>(correction_orientations);
	}
	else
	{
		internal_setup_subframe_accurate_template_param<BLEND_METHOD, REMAP_NODES, false>(correction_orientations);
	}
}

template<long BLEND_METHOD>
static void internal_setup_remapping_template_param(real_orientation *correction_orientations)
{
	if (g_settings.remap_setting == k_no_remapping)
	{
		internal_setup_destination_mask_template_param<BLEND_METHOD, k_no_remapping>(correction_orientations);
	}
	else if (g_settings.remap_setting == k_remap_nodes)
	{
		internal_setup_destination_mask_template_param<BLEND_METHOD, k_remap_nodes>(correction_orientations);
	}
	else if (g_settings.remap_setting == k_remap_nodes_root_translation_and_scale_only)
	{
		internal_setup_destination_mask_template_param<BLEND_METHOD, k_remap_nodes_root_translation_and_scale_only>(correction_orientations);
	}
}

static void internal_compute_node_orientations_using_codec(real_orientation *correction_orientations)
{
	if (g_settings.blend_method == k_no_blend)
	{
		internal_setup_remapping_template_param<k_no_blend>(correction_orientations);
	}
	else if (g_settings.blend_method == k_interpolate_blend)
	{
		internal_setup_remapping_template_param<k_interpolate_blend>(correction_orientations);
	}
	else if (g_settings.blend_method == k_overlay_blend)
	{
		internal_setup_remapping_template_param<k_overlay_blend>(correction_orientations);
	}
	else if (g_settings.blend_method == k_weighted_overlay_blend)
	{
		internal_setup_remapping_template_param<k_weighted_overlay_blend>(correction_orientations);
	}
	else if (g_settings.blend_method == k_object_space_correction_blend)
	{
		internal_setup_remapping_template_param<k_object_space_correction_blend>(correction_orientations);
	}
}

static void internal_compute_node_orientations(c_model_animation_graph const *graph, c_model_animation const *animation, c_animation_data const *animation_data, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate, bool dual_frame, real dual_frame_time, real dual_blend_rate)
{
	c_profile_section_scoped scope(L"internal_compute_node_orientations");

	match_assert(THIS_FILE, 828, animation);

	if (weight > _real_epsilon)
	{
		long low_frame = real_to_long_chop(frame_time);
		long last_frame = animation->get_frame_count() - 1;

		ensure_correction_masks();
		get_correction_rotation_flags()->clear();
		get_correction_translation_flags()->clear();
		get_correction_scale_flags()->clear();

		g_settings.total_source_nodes = total_nodes;
		g_settings.total_destination_nodes = total_nodes;
		g_settings.frame_index_a = PIN(low_frame, 0, last_frame);
		g_settings.frame_index_b = g_settings.frame_index_a;
		g_settings.subframe_time = 0.0f;
		g_settings.blend_weight = 1.0f;
		g_settings.animation = animation;
		g_settings.node_remap_data = node_remap_data;
		g_settings.destination_node_mask = destination_node_mask;
		g_settings.data_header = NULL;
		memset(&g_settings.decompressors, 0, sizeof(g_settings.decompressors));
		g_settings.rotation_bit_flags = NULL;
		g_settings.translation_bit_flags = NULL;
		g_settings.scale_bit_flags = NULL;
		g_settings.destination_orientation_list = orientation_list;
		g_settings.dual_frame = dual_frame;

		if (dual_frame)
		{
			match_assert(THIS_FILE, 864, subframe_accurate);
			match_assert(THIS_FILE, 865, dual_blend_rate> 0.0f && dual_blend_rate < 1.0f);

			long dual_low_frame = real_to_long_chop(dual_frame_time);

			g_settings.dual_frame_index_a = PIN(dual_low_frame, 0, last_frame);
			g_settings.dual_frame_index_b = PIN(dual_low_frame + 1, 0, last_frame);
			g_settings.dual_subframe_time = dual_frame_time - g_settings.dual_frame_index_a;
			g_settings.frame_index_b = PIN(g_settings.frame_index_a + 1, 0, last_frame);
			g_settings.subframe_time = frame_time - g_settings.frame_index_a;
			g_settings.dual_blend_rate = dual_blend_rate;
		}
		else if (subframe_accurate)
		{
			if (g_settings.frame_index_a == last_frame)
			{
				subframe_accurate = false;
			}
			else
			{
				g_settings.frame_index_b = PIN(g_settings.frame_index_a + 1, 0, last_frame);
				g_settings.subframe_time = frame_time - g_settings.frame_index_a;

				if (g_settings.subframe_time < _real_epsilon)
				{
					g_settings.subframe_time = 0.0f;
					subframe_accurate = false;
				}
				else if (g_settings.subframe_time > 1.0f - _real_epsilon)
				{
					g_settings.frame_index_a++;
					g_settings.subframe_time = 0.0f;
					subframe_accurate = false;
				}
			}
		}

		g_settings.remap_setting = k_no_remapping;

		if (g_settings.node_remap_data != NULL)
		{
			if (TEST_BIT(node_remap_data->inheritance_flags, k_inherit_root_trans_scale_only))
			{
				g_settings.remap_setting = k_remap_nodes_root_translation_and_scale_only;
			}
			else
			{
				g_settings.remap_setting = k_remap_nodes;
			}

			match_assert(THIS_FILE, 912, g_settings.node_remap_data->node_remap_flags.offset_from_base_address!=NONE);
			match_assert(THIS_FILE, 913, g_settings.node_remap_data->node_remap_flags.count >= BIT_VECTOR_SIZE_IN_LONGS(g_settings.animation->node_count));
			match_assert(THIS_FILE, 914, g_settings.node_remap_data->node_remap.offset_from_base_address!=NONE);
			match_assert(THIS_FILE, 915, g_settings.node_remap_data->node_remap.count >= g_settings.animation->node_count);

			g_settings.total_source_nodes = g_settings.animation->node_count;
		}
		else
		{
			g_settings.total_source_nodes = MIN(g_settings.total_destination_nodes, g_settings.animation->node_count);
		}

		g_settings.blend_method = k_no_blend;
		bool full_weight = weight > 1.0f - _real_epsilon;

		if (animation->animation_type == _animation_overlay)
		{
			g_settings.blend_method = full_weight ? k_overlay_blend : k_weighted_overlay_blend;
			g_settings.blend_weight = weight;
		}
		else if (!full_weight)
		{
			g_settings.blend_method = k_interpolate_blend;
			g_settings.blend_weight = weight;
		}

		if (animation->animation_type == _animation_base && animation_data->contains_default_data())
		{
			g_settings.data_header = (s_animation_codec_header const *)animation_data->get_default_data();
			g_settings.decompressors = g_codec_descriptions[g_settings.data_header->compression_type].decompression_set[_whole_frame_decompression];
			g_settings.rotation_bit_flags = animation_data->get_static_rotation_flags();
			g_settings.translation_bit_flags = animation_data->get_static_translation_flags();
			g_settings.scale_bit_flags = animation_data->get_static_scale_flags();
			g_settings.subframe_accurate = false;

			internal_compute_node_orientations_using_codec(NULL);
		}

		if (animation_data->contains_compressed_data())
		{
			real_orientation correction_orientations[k_max_nodes_per_animation];
			if (g_settings.blend_method == k_no_blend
				&& build_object_space_correction_data(graph, animation, node_remap_data, total_nodes, orientation_list, correction_orientations))
			{
				g_settings.blend_method = k_object_space_correction_blend;
			}

			g_settings.data_header = (s_animation_codec_header const *)animation_data->get_compressed_data();
			g_settings.decompressors = g_codec_descriptions[g_settings.data_header->compression_type].decompression_set[subframe_accurate ? _subframe_decompression : _whole_frame_decompression];
			g_settings.rotation_bit_flags = animation_data->get_animated_rotation_flags();
			g_settings.translation_bit_flags = animation_data->get_animated_translation_flags();
			g_settings.scale_bit_flags = animation_data->get_animated_scale_flags();
			g_settings.subframe_accurate = subframe_accurate;

			internal_compute_node_orientations_using_codec(correction_orientations);
		}
	}
}

void compute_node_orientations(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real frame_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list, bool subframe_accurate)
{
	match_assert(THIS_FILE, 1050, graph);
	match_assert(THIS_FILE, 1051, animation_id.valid());
	match_assert(THIS_FILE, 1052, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);

	byte const *address = animation_data.base_address();
	byte const *data_limit = address + MIN(animation_data.total_size(), MAXIMUM_PREFETCH_SIZE);
	while (address < data_limit)
	{
		sse_prefetch(address);
		address += CACHE_LINE_SIZE;
	}

	internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time, weight, node_remap_data, destination_node_mask, orientation_list, subframe_accurate, false, 0.0f, 0.0f);
}

void compute_node_orientations_from_blend_screen(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real yaw, real pitch, animation_aiming_screen_bounds const *const blend_screen, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list)
{
	match_assert(THIS_FILE, 1109, graph);
	match_assert(THIS_FILE, 1110, animation_id.valid());
	match_assert(THIS_FILE, 1111, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);

	long yaw_frame_count = blend_screen->positive_yaw_frame_count + blend_screen->negative_yaw_frame_count + 1;
	long pitch_frame_count = blend_screen->positive_pitch_frame_count + blend_screen->negative_pitch_frame_count + 1;

	real yaw_delta = yaw < 0.0f ? blend_screen->negative_yaw_delta : blend_screen->positive_yaw_delta;
	real real_yaw_index = yaw_delta < k_real_epsilon ? 0.0f : yaw / yaw_delta;
	real_yaw_index = PIN(real_yaw_index, -blend_screen->negative_yaw_frame_count, blend_screen->positive_yaw_frame_count);
	real_yaw_index += blend_screen->negative_yaw_frame_count;

	real pitch_delta = pitch < 0.0f ? blend_screen->negative_pitch_delta : blend_screen->positive_pitch_delta;
	real real_pitch_index = pitch_delta < k_real_epsilon ? 0.0f : pitch / pitch_delta;
	real_pitch_index = PIN(real_pitch_index, -blend_screen->negative_pitch_frame_count, blend_screen->positive_pitch_frame_count);
	real_pitch_index += blend_screen->negative_pitch_frame_count;

	match_assert(THIS_FILE, 1134, (real_yaw_index >= 0.0f) && (real_yaw_index <= yaw_frame_count-1));
	match_assert(THIS_FILE, 1135, (real_pitch_index >= 0.0f) && (real_pitch_index <= pitch_frame_count-1));

	real floor_pitch_index = floorf(real_pitch_index);
	real ceil_pitch_index = ceilf(real_pitch_index);
	floor_pitch_index = PIN(floor_pitch_index, 0.0f, (real)(pitch_frame_count - 1));
	ceil_pitch_index = PIN(ceil_pitch_index, 0.0f, (real)(pitch_frame_count - 1));

	real frame_time_a = yaw_frame_count * floor_pitch_index + real_yaw_index;
	real frame_time_b = yaw_frame_count * ceil_pitch_index + real_yaw_index;
	real frame_time_a_scale = ceil_pitch_index - real_pitch_index;
	real frame_time_b_scale = real_pitch_index - floor_pitch_index;

	if (frame_time_b_scale < _real_epsilon)
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_a, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
	}
	else if (frame_time_a_scale < _real_epsilon)
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_b, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
	}
	else
	{
		internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time_a, weight, node_remap_data, destination_node_mask, orientation_list, true, true, frame_time_b, frame_time_b_scale);
	}
}

void compute_node_orientations_at_fractional_time(c_model_animation_graph const *graph, c_animation_id animation_id, long total_nodes, real fractional_time, real weight, s_animation_inheritence const *node_remap_data, c_static_flags<k_max_nodes_per_animation> const *destination_node_mask, real_orientation *orientation_list)
{
	match_assert(THIS_FILE, 1261, graph);
	match_assert(THIS_FILE, 1262, animation_id.valid());
	match_assert(THIS_FILE, 1263, orientation_list);

	c_model_animation const *animation = graph->get_animation(animation_id);
	c_animation_data animation_data;
	graph->get_animation_data(animation_id, &animation_data);
	real frame_time = animation->get_frame_time_from_fractional_time(fractional_time);

	internal_compute_node_orientations(graph, animation, &animation_data, total_nodes, frame_time, weight, node_remap_data, destination_node_mask, orientation_list, true, false, 0.0f, 0.0f);
}

void compute_base_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list)
{
	g_settings.blend_method = k_no_blend;
	g_settings.remap_setting = k_no_remapping;
	g_settings.total_source_nodes = total_orientations;
	g_settings.total_destination_nodes = total_orientations;
	g_settings.frame_index_a = frame_index;
	g_settings.frame_index_b = frame_index;
	g_settings.subframe_time = 0.0f;
	g_settings.blend_weight = 0.0f;
	g_settings.animation = animation;
	g_settings.node_remap_data = NULL;
	g_settings.destination_node_mask = NULL;
	g_settings.data_header = data_header;
	g_settings.decompressors = g_codec_descriptions[data_header->compression_type].decompression_set[_whole_frame_decompression];
	g_settings.rotation_bit_flags = animation_data->get_animated_rotation_flags();
	g_settings.translation_bit_flags = animation_data->get_animated_translation_flags();
	g_settings.scale_bit_flags = animation_data->get_animated_scale_flags();
	g_settings.destination_orientation_list = orientation_list;
	g_settings.dual_frame = false;

	internal_compute_node_orientations_using_codec(NULL);
}

void compute_default_node_orientations_from_buffer(c_model_animation const *animation, c_animation_data const *animation_data, s_animation_codec_header const *data_header, unsigned long frame_index, unsigned long total_orientations, real_orientation *orientation_list)
{
	g_settings.blend_method = k_no_blend;
	g_settings.remap_setting = k_no_remapping;
	g_settings.total_source_nodes = total_orientations;
	g_settings.total_destination_nodes = total_orientations;
	g_settings.frame_index_a = frame_index;
	g_settings.frame_index_b = frame_index;
	g_settings.subframe_time = 0.0f;
	g_settings.blend_weight = 0.0f;
	g_settings.animation = animation;
	g_settings.node_remap_data = NULL;
	g_settings.destination_node_mask = NULL;
	g_settings.data_header = data_header;
	g_settings.decompressors = g_codec_descriptions[data_header->compression_type].decompression_set[_whole_frame_decompression];
	g_settings.rotation_bit_flags = animation_data->get_static_rotation_flags();
	g_settings.translation_bit_flags = animation_data->get_static_translation_flags();
	g_settings.scale_bit_flags = animation_data->get_static_scale_flags();
	g_settings.destination_orientation_list = orientation_list;
	g_settings.dual_frame = false;

	internal_compute_node_orientations_using_codec(NULL);
}

static bool build_object_space_correction_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_inheritence const *node_remap_data, long destination_node_count, real_orientation *orientation_list, real_orientation *correction_orientations)
{
	bool result = false;

	match_assert(THIS_FILE, 1365, graph);
	match_assert(THIS_FILE, 1366, animation);
	match_assert(THIS_FILE, 1367, orientation_list);
	match_assert(THIS_FILE, 1368, destination_node_count<=k_max_nodes_per_animation);
	match_assert(THIS_FILE, 1369, destination_node_count<=graph->get_node_count());
	match_assert(THIS_FILE, 1370, destination_node_count>0);
	match_assert(THIS_FILE, 1371, !node_remap_data || (node_remap_data->node_remap_flags.offset_from_base_address!=NONE && node_remap_data->node_remap.offset_from_base_address!=NONE));

	if (animation->object_space_nodes.count > 0)
	{
		for (long object_space_node_index = 0; object_space_node_index < animation->object_space_nodes.count; object_space_node_index++)
		{
			s_object_space_node_data const *object_space_node = TAG_BLOCK_GET_ELEMENT(&animation->object_space_nodes, object_space_node_index, s_object_space_node_data const);
			long graph_node_index = object_space_node->node_index;

			if (node_remap_data == NULL || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1382, (unsigned long*)tag_block_get_address(&node_remap_data->node_remap_flags)), object_space_node->node_index))
			{
				if (node_remap_data != NULL)
				{
					match_assert(THIS_FILE, 1387, node_remap_data->node_remap.offset_from_base_address!=NONE);
					match_assert(THIS_FILE, 1388, object_space_node_index<node_remap_data->node_remap.count);

					short const *node_remap_table = (short const *)tag_block_get_address(&node_remap_data->node_remap);
					graph_node_index = node_remap_table[graph_node_index];
				}

				if (graph_node_index >= 0 && graph_node_index < destination_node_count)
				{
					animation_graph_node const *node = graph->get_node(graph_node_index);
					long parent_index = node->parent_node_index;
					ORIENTATION_ALIGN real_orientation object_orientation = orientation_list[graph_node_index];

					while (parent_index != NONE)
					{
						match_assert(THIS_FILE, 1403, parent_index>=0 && parent_index<destination_node_count);

						orientations_multiply(&orientation_list[parent_index], &object_orientation, &object_orientation);
						animation_graph_node const *parent_node = graph->get_node(parent_index);
						parent_index = parent_node->parent_node_index;
					}

					ORIENTATION_ALIGN real_orientation inv_object_orientation;
					ORIENTATION_ALIGN real_orientation object_space_orientation;
					ORIENTATION_ALIGN real_orientation correction_orientation;

					orientation_inverse(&object_orientation, &inv_object_orientation);
					object_space_node->orientation.decompress(&object_space_orientation);
					orientations_multiply(&inv_object_orientation, &object_space_orientation, &correction_orientation);

					long child_index = node->first_child_node_index;
					while (child_index >= 0)
					{
						if (child_index < destination_node_count)
						{
							correction_orientations[child_index] = correction_orientation;
							get_correction_rotation_flags()->set(child_index, TEST_BIT(object_space_node->component_flags, _orientation_component_rotation));
							get_correction_translation_flags()->set(child_index, TEST_BIT(object_space_node->component_flags, _orientation_component_translation));
							get_correction_scale_flags()->set(child_index, TEST_BIT(object_space_node->component_flags, _orientation_component_scale));
							result = true;
						}

						animation_graph_node const *child_node = graph->get_node(child_index);
						child_index = child_node->next_sibling_node_index;
					}
				}
			}
		}
	}

	return result;
}
