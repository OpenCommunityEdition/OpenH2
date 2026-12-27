/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "animations/animation_compression_stats.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#include "animations/codecs/uncompressed_static_data_codec.h"
#include "cache/cache_files.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "..\\animations\\animation_compression_stats.cpp"

/* ---------- types */

struct s_component_statistics
{
	long node_count;
	long frame_count;
	long key_count;
};

struct s_animation_statistics
{
	long total_size;
	long uncompressed_size;
	long frame_count;
	long movement_size;
	long pill_offset_size;
	long static_flags_size;
	long static_size;
	s_component_statistics static_components[k_total_orientation_components];
	long animated_flags_size;
	long animated_size;
	s_component_statistics animated_components[k_total_orientation_components];
	long codec;
	real compression_rate;
};

struct s_value_range
{
	real minimum;
	real maximum;
	real average;
};

struct s_codec_statistics
{
	long animation_count;
	s_value_range error;
	s_value_range rate;
	s_value_range score;
	s_animation_statistics totals;
};

/* ---------- globals */

extern c_codec_description g_codec_descriptions[k_total_animation_codecs];

static s_codec_statistics g_codec_statistics[k_total_animation_codecs];
static s_animation_statistics g_total_statistics;
static long g_total_graphs;
static long g_total_nodes;
static long g_total_animations;
static long g_total_graph_size;

/* ---------- code */

void animation_compression_log_begin(char const *name)
{
}

void animation_compression_log_end()
{
}

void animation_compression_log_printf(char const *format, ...)
{
}

void animation_compression_log_animation(c_model_animation_graph const *graph, c_model_animation const *animation)
{
}

static void write_column_names(s_file_reference *file, char const *name)
{
	file_printf(file, "% 100s", name);
	file_printf(file, " % 8s", "bytes");
	file_printf(file, " % 8s", "frames");
	file_printf(file, " % 8s", "movement");
	file_printf(file, " % 8s", "pill");
	file_printf(file, " % 12s", "static_flags");
	file_printf(file, " % 12s", "static_bytes");
	file_printf(file, " static_rot<%8s, %8s>", "nodes", "keys");
	file_printf(file, " static_trs<%8s, %8s>", "nodes", "keys");
	file_printf(file, " static_scl<%8s, %8s>", "nodes", "keys");
	file_printf(file, " % 9s", "ani_flags");
	file_printf(file, " % 9s", "ani_bytes");
	file_printf(file, " ani_rot<%8s, %8s>", "nodes", "keys");
	file_printf(file, " ani_trs<%8s, %8s>", "nodes", "keys");
	file_printf(file, " ani_scl<%8s, %8s>", "nodes", "keys");
	file_printf(file, " % 9s", "ani_codec");
	file_printf(file, " % 9s", "ani_rate");
	file_printf(file, "\r\n");
}

/* nothing looks at name */
static void write_separator(s_file_reference *file, char const *name)
{
	file_printf(file, "% 100s", " ");
	file_printf(file, " % 8s", "----");
	file_printf(file, " % 8s", "------");
	file_printf(file, " % 8s", "--------");
	file_printf(file, " % 8s", "----");
	file_printf(file, " % 12s", "-----");
	file_printf(file, " % 12s", "-----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, " % 9s", "-----");
	file_printf(file, " % 9s", "-----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, "     %8s  %8s ", "-----", "----");
	file_printf(file, " % 9s", "-----");
	file_printf(file, " % 9s", "----");
	file_printf(file, "\r\n");
}

static void write_statistics(s_file_reference *file, char const *name, s_animation_statistics const *statistics)
{
	file_printf(file, "% 100s", name);
	file_printf(file, " % 8d", statistics->total_size);
	file_printf(file, " % 8d", statistics->frame_count);
	file_printf(file, " % 8d", statistics->movement_size);
	file_printf(file, " % 8d", statistics->pill_offset_size);
	file_printf(file, " % 12d", statistics->static_flags_size);
	file_printf(file, " % 12d", statistics->static_size);
	file_printf(file, " static_rot<%8d, %8d>", statistics->static_components[_orientation_component_rotation].node_count, statistics->static_components[_orientation_component_rotation].key_count);
	file_printf(file, " static_trs<%8d, %8d>", statistics->static_components[_orientation_component_translation].node_count, statistics->static_components[_orientation_component_translation].key_count);
	file_printf(file, " static_scl<%8d, %8d>", statistics->static_components[_orientation_component_scale].node_count, statistics->static_components[_orientation_component_scale].key_count);
	file_printf(file, " % 9d", statistics->animated_flags_size);
	file_printf(file, " % 9d", statistics->animated_size);
	file_printf(file, " ani_rot<%8d, %8d>", statistics->animated_components[_orientation_component_rotation].node_count, statistics->animated_components[_orientation_component_rotation].key_count);
	file_printf(file, " ani_trs<%8d, %8d>", statistics->animated_components[_orientation_component_translation].node_count, statistics->animated_components[_orientation_component_translation].key_count);
	file_printf(file, " ani_scl<%8d, %8d>", statistics->animated_components[_orientation_component_scale].node_count, statistics->animated_components[_orientation_component_scale].key_count);
	file_printf(file, " % 9d", statistics->codec);
	file_printf(file, " % 2.02f", statistics->compression_rate);
	file_printf(file, "\r\n");
}

static void write_graph_statistics(s_file_reference *file, long graph_index)
{
	if (graph_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(graph_index);
		long animation_count = graph->get_animation_count();
		long node_count = graph->get_node_count();
		s_animation_statistics graph_compression_stats;

		file_printf(file, "% 100s SIZE:%8d  NODES:%8d  ANIMATIONS:%8d\r\n", tag_get_name(graph_index), tag_size(graph_index), node_count, animation_count);
		g_total_graphs++;
		g_total_graph_size += tag_size(graph_index);
		g_total_nodes += node_count;
		g_total_animations += animation_count;
		write_column_names(file, "ANIMATION");
		csmemset(&graph_compression_stats, 0, sizeof(graph_compression_stats));

		for (long animation_index = 0; animation_index < animation_count; animation_index++)
		{
			c_model_animation const *animation = graph->get_local_animation(animation_index);
			c_animation_data animation_data;
			s_animation_statistics compression_stats;

			animation->get_local_animation_data(&animation_data);
			csmemset(&compression_stats, 0, sizeof(compression_stats));
			compression_stats.total_size = animation->animation_tag_data.size;
			compression_stats.uncompressed_size = animation->data_sizes.get_uncompressed_data_size();
			compression_stats.frame_count = animation->frame_count;
			compression_stats.movement_size = animation->data_sizes.get_movement_data_size();
			compression_stats.pill_offset_size = animation->data_sizes.get_pill_offset_data_size();
			compression_stats.static_flags_size = animation->data_sizes.get_static_node_flags_data_size();
			compression_stats.static_size = animation->data_sizes.get_default_data_size();
			compression_stats.animated_flags_size = animation->data_sizes.get_animated_node_flags_data_size();
			compression_stats.animated_size = animation->data_sizes.get_compressed_data_size();

			if (animation->contains_static_node_flags_data())
			{
				unsigned long const *static_flags;

				static_flags = animation_data.get_static_rotation_flags();
				compression_stats.static_components[_orientation_component_rotation].node_count = static_flags ? bit_vector_count_bits(static_flags, node_count) : 0;
				compression_stats.static_components[_orientation_component_rotation].frame_count = compression_stats.static_components[_orientation_component_rotation].key_count = compression_stats.static_components[_orientation_component_rotation].node_count;
				static_flags = animation_data.get_static_translation_flags();
				compression_stats.static_components[_orientation_component_translation].node_count = static_flags ? bit_vector_count_bits(static_flags, node_count) : 0;
				compression_stats.static_components[_orientation_component_translation].frame_count = compression_stats.static_components[_orientation_component_translation].key_count = compression_stats.static_components[_orientation_component_translation].node_count;
				static_flags = animation_data.get_static_scale_flags();
				compression_stats.static_components[_orientation_component_scale].node_count = static_flags ? bit_vector_count_bits(static_flags, node_count) : 0;
				compression_stats.static_components[_orientation_component_scale].frame_count = compression_stats.static_components[_orientation_component_scale].key_count = compression_stats.static_components[_orientation_component_scale].node_count;
			}

			long codec = _no_compression_codec;

			if (animation->contains_compressed_data())
			{
				s_animation_codec_header const *compressed_data_header = (s_animation_codec_header const *)animation_data.get_compressed_data();

				match_assert(THIS_FILE, 547, compressed_data_header->compression_type>=0 && compressed_data_header->compression_type<k_total_animation_codecs);

				codec = compressed_data_header->compression_type;
				compression_stats.codec = codec;
				compression_stats.compression_rate = compressed_data_header->compression_rate;
				compression_stats.animated_components[_orientation_component_rotation].node_count = compressed_data_header->total_rotated_nodes;
				compression_stats.animated_components[_orientation_component_rotation].frame_count = compression_stats.animated_components[_orientation_component_rotation].key_count = compression_stats.animated_components[_orientation_component_rotation].node_count * animation->frame_count;
				compression_stats.animated_components[_orientation_component_translation].node_count = compressed_data_header->total_translated_nodes;
				compression_stats.animated_components[_orientation_component_translation].frame_count = compression_stats.animated_components[_orientation_component_translation].key_count = compression_stats.animated_components[_orientation_component_translation].node_count * animation->frame_count;
				compression_stats.animated_components[_orientation_component_scale].node_count = compressed_data_header->total_scaled_nodes;
				compression_stats.animated_components[_orientation_component_scale].frame_count = compression_stats.animated_components[_orientation_component_scale].key_count = compression_stats.animated_components[_orientation_component_scale].node_count * animation->frame_count;

				if (g_codec_descriptions[codec].type == k_small_key_frame_codec || g_codec_descriptions[codec].type == k_large_key_frame_codec)
				{
					byte const *keyframe_data = (byte const *)compressed_data_header;
					long rotation_offset = sizeof(s_keyframe_codec_header);
					unsigned long const *key_data = (unsigned long const *)(keyframe_data + rotation_offset);
					long node_index = 0;

					compression_stats.animated_components[_orientation_component_rotation].key_count = 0;

					for (node_index = 0; node_index < compressed_data_header->total_rotated_nodes; node_index++)
					{
						compression_stats.animated_components[_orientation_component_rotation].key_count += key_data[node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
					}

					key_data = (unsigned long const *)(keyframe_data + ((s_animation_codec_header const *)keyframe_data)->translation_offset);
					compression_stats.animated_components[_orientation_component_translation].key_count = 0;

					for (node_index = 0; node_index < compressed_data_header->total_translated_nodes; node_index++)
					{
						compression_stats.animated_components[_orientation_component_translation].key_count += key_data[node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
					}

					key_data = (unsigned long const *)(keyframe_data + ((s_animation_codec_header const *)keyframe_data)->translation_offset);
					compression_stats.animated_components[_orientation_component_scale].key_count = 0;

					for (node_index = 0; node_index < compressed_data_header->total_scaled_nodes; node_index++)
					{
						compression_stats.animated_components[_orientation_component_scale].key_count += key_data[node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
					}
				}

				real score = compute_codec_score(compressed_data_header->error_value, compressed_data_header->compression_rate);

				if (g_codec_statistics[codec].animation_count == 1)
				{
					g_codec_statistics[codec].error.minimum = compressed_data_header->error_value;
					g_codec_statistics[codec].error.maximum = compressed_data_header->error_value;
					g_codec_statistics[codec].rate.minimum = compressed_data_header->compression_rate;
					g_codec_statistics[codec].rate.maximum = compressed_data_header->compression_rate;
					g_codec_statistics[codec].score.minimum = score;
					g_codec_statistics[codec].score.maximum = score;
				}
				else
				{
					g_codec_statistics[codec].error.minimum = MIN(g_codec_statistics[codec].error.minimum, compressed_data_header->error_value);
					g_codec_statistics[codec].error.maximum = MAX(g_codec_statistics[codec].error.maximum, compressed_data_header->error_value);
					g_codec_statistics[codec].rate.minimum = MIN(g_codec_statistics[codec].rate.minimum, compressed_data_header->compression_rate);
					g_codec_statistics[codec].rate.maximum = MAX(g_codec_statistics[codec].rate.maximum, compressed_data_header->compression_rate);
					g_codec_statistics[codec].score.minimum = MIN(g_codec_statistics[codec].score.minimum, score);
					g_codec_statistics[codec].score.maximum = MAX(g_codec_statistics[codec].score.maximum, score);
				}

				g_codec_statistics[codec].error.average += compressed_data_header->error_value;
				g_codec_statistics[codec].rate.average += compressed_data_header->compression_rate;
				g_codec_statistics[codec].score.average += score;
			}

			g_codec_statistics[codec].animation_count++;
			g_codec_statistics[codec].totals.total_size += compression_stats.total_size;
			g_codec_statistics[codec].totals.frame_count += compression_stats.frame_count;
			g_codec_statistics[codec].totals.movement_size += compression_stats.movement_size;
			g_codec_statistics[codec].totals.pill_offset_size += compression_stats.pill_offset_size;
			g_codec_statistics[codec].totals.static_flags_size += compression_stats.static_flags_size;
			g_codec_statistics[codec].totals.static_size += compression_stats.static_size;
			g_codec_statistics[codec].totals.animated_flags_size += compression_stats.animated_flags_size;
			g_codec_statistics[codec].totals.animated_size += compression_stats.animated_size;
			g_codec_statistics[codec].totals.compression_rate += compression_stats.compression_rate;

			for (long component = 0; component < k_total_orientation_components; component++)
			{
				g_codec_statistics[codec].totals.static_components[component].node_count += compression_stats.static_components[component].node_count;
				g_codec_statistics[codec].totals.static_components[component].frame_count += compression_stats.static_components[component].frame_count;
				g_codec_statistics[codec].totals.static_components[component].key_count += compression_stats.static_components[component].key_count;
				g_codec_statistics[codec].totals.animated_components[component].node_count += compression_stats.animated_components[component].node_count;
				g_codec_statistics[codec].totals.animated_components[component].frame_count += compression_stats.animated_components[component].frame_count;
				g_codec_statistics[codec].totals.animated_components[component].key_count += compression_stats.animated_components[component].key_count;
			}

			write_statistics(file, string_id_get_string_const(animation->name), &compression_stats);

			g_total_statistics.total_size += compression_stats.total_size;
			g_total_statistics.frame_count += compression_stats.frame_count;
			g_total_statistics.movement_size += compression_stats.movement_size;
			g_total_statistics.pill_offset_size += compression_stats.pill_offset_size;
			g_total_statistics.static_flags_size += compression_stats.static_flags_size;
			g_total_statistics.static_size += compression_stats.static_size;
			g_total_statistics.animated_flags_size += compression_stats.animated_flags_size;
			g_total_statistics.animated_size += compression_stats.animated_size;
			g_total_statistics.compression_rate += compression_stats.compression_rate;

			graph_compression_stats.total_size += compression_stats.total_size;
			graph_compression_stats.frame_count += compression_stats.frame_count;
			graph_compression_stats.movement_size += compression_stats.movement_size;
			graph_compression_stats.pill_offset_size += compression_stats.pill_offset_size;
			graph_compression_stats.static_flags_size += compression_stats.static_flags_size;
			graph_compression_stats.static_size += compression_stats.static_size;
			graph_compression_stats.animated_flags_size += compression_stats.animated_flags_size;
			graph_compression_stats.animated_size += compression_stats.animated_size;
			graph_compression_stats.compression_rate += compression_stats.compression_rate;

			for (long component = 0; component < k_total_orientation_components; component++)
			{
				g_total_statistics.static_components[component].node_count += compression_stats.static_components[component].node_count;
				g_total_statistics.static_components[component].frame_count += compression_stats.static_components[component].frame_count;
				g_total_statistics.static_components[component].key_count += compression_stats.static_components[component].key_count;
				g_total_statistics.animated_components[component].node_count += compression_stats.animated_components[component].node_count;
				g_total_statistics.animated_components[component].frame_count += compression_stats.animated_components[component].frame_count;
				g_total_statistics.animated_components[component].key_count += compression_stats.animated_components[component].key_count;
				graph_compression_stats.static_components[component].node_count += compression_stats.static_components[component].node_count;
				graph_compression_stats.static_components[component].frame_count += compression_stats.static_components[component].frame_count;
				graph_compression_stats.static_components[component].key_count += compression_stats.static_components[component].key_count;
				graph_compression_stats.animated_components[component].node_count += compression_stats.animated_components[component].node_count;
				graph_compression_stats.animated_components[component].frame_count += compression_stats.animated_components[component].frame_count;
				graph_compression_stats.animated_components[component].key_count += compression_stats.animated_components[component].key_count;
			}
		}

		if (animation_count)
		{
			graph_compression_stats.compression_rate /= animation_count;
		}

		write_separator(file, "+ ");
		write_statistics(file, "GRAPH TOTALS", &graph_compression_stats);
		file_printf(file, "\r\n");
	}
}

void write_static_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_file_reference *file, char const *prefix)
{
	if (animation->contains_default_data())
	{
		c_animation_data animation_data;

		animation->get_local_animation_data(&animation_data);

		s_animation_codec_header const *header = (s_animation_codec_header const *)animation_data.get_default_data();
		real_orientation orientation;

		csmemset(&orientation, 0, sizeof(orientation));

		unsigned long node_index = 0;

		g_settings.data_header = header;
		g_settings.frame_index_a = 0;
		g_settings.frame_index_b = 0;
		g_settings.subframe_time = 0.0f;
		g_workspace.rotation_node_index = 0;
		g_workspace.translation_node_index = 0;
		g_workspace.scale_node_index = 0;
		g_workspace.output = &orientation;

		if (prefix)
		{
			file_printf(file, prefix);
		}

		file_printf(file, "static rotation data\r\n");

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			if (animation_data.node_contains_static_rotation_data((short)node_index))
			{
				if (prefix)
				{
					file_printf(file, prefix);
				}

				animation_graph_node const *node = graph->get_node(node_index);
				char const *name = string_id_get_string_const(node->name);

				file_printf(file, " node %2i %24s ", node_index, name);
				c_uncompressed_static_data_codec::fast_decompress_rotation();
				g_workspace.rotation_node_index++;
				file_printf(file, " i:%-4.04f j:%-4.04f k:%-4.04f w:%-4.04f\r\n", orientation.rotation.v.i, orientation.rotation.v.j, orientation.rotation.v.k, orientation.rotation.w);
			}
		}

		if (prefix)
		{
			file_printf(file, prefix);
		}

		file_printf(file, "static translation data\r\n");

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			if (animation_data.node_contains_static_translation_data((short)node_index))
			{
				if (prefix)
				{
					file_printf(file, prefix);
				}

				animation_graph_node const *node = graph->get_node(node_index);
				char const *name = string_id_get_string_const(node->name);

				file_printf(file, " node %2i %24s ", node_index, name);
				c_uncompressed_static_data_codec::fast_decompress_translation();
				g_workspace.translation_node_index++;
				file_printf(file, " x:%-4.04f y:%-4.04f z:%-4.04f\r\n", orientation.translation.x, orientation.translation.y, orientation.translation.z);
			}
		}

		if (prefix)
		{
			file_printf(file, prefix);
		}

		file_printf(file, "static scale data\r\n");

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			if (animation_data.node_contains_static_scale_data((short)node_index))
			{
				if (prefix)
				{
					file_printf(file, prefix);
				}

				animation_graph_node const *node = graph->get_node(node_index);
				char const *name = string_id_get_string_const(node->name);

				file_printf(file, " node %2i %24s ", node_index, name);
				c_uncompressed_static_data_codec::fast_decompress_scale();
				g_workspace.scale_node_index++;
				file_printf(file, " s:%-4.04f \r\n", orientation.scale);
			}
		}
	}
}

/* a line for each node, with an X for each frame that is a key */
template<typename t_time>
void write_keys(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *header, s_file_reference *file, char const *prefix)
{
	long rotation_offset = sizeof(s_keyframe_codec_header);
	c_animation_data animation_data;

	animation->get_local_animation_data(&animation_data);

	s_keyframe_codec_header const *keyframe_header = (s_keyframe_codec_header const *)header;
	unsigned long frame_index = 0;
	unsigned long node_index = 0;
	long rotation_node_index = NONE;
	long translation_node_index = NONE;
	long scale_node_index = NONE;

	if (prefix)
	{
		file_printf(file, prefix);
	}

	file_printf(file, "rotation keys\r\n");

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (animation_data.node_contains_animated_rotation_data((short)node_index))
		{
			rotation_node_index++;

			if (prefix)
			{
				file_printf(file, prefix);
			}

			animation_graph_node const *node = graph->get_node(node_index);
			char const *name = string_id_get_string_const(node->name);

			file_printf(file, " node %2i %24s {", node_index, name);

			for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
			{
				unsigned long const *key_data = (unsigned long const *)((byte const *)keyframe_header + rotation_offset);
				t_time const *key_times = (t_time const *)((byte const *)keyframe_header + keyframe_header->rotation_key_time_offset);
				unsigned long first_key_index = key_data[rotation_node_index] >> KEYFRAME_KEY_COUNT_BITS;

				key_times += first_key_index;

				long key_count = key_data[rotation_node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
				long key_index = find_key_index<t_time>(key_times, key_count, frame_index);
				unsigned long key_time = key_times[key_index];

				if (key_time == frame_index)
				{
					file_printf(file, "X");
				}
				else
				{
					file_printf(file, "-");
				}
			}

			file_printf(file, "}\r\n");
		}
	}

	if (prefix)
	{
		file_printf(file, prefix);
	}

	file_printf(file, "translation keys\r\n");

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (animation_data.node_contains_animated_translation_data((short)node_index))
		{
			translation_node_index++;

			if (prefix)
			{
				file_printf(file, prefix);
			}

			animation_graph_node const *node = graph->get_node(node_index);
			char const *name = string_id_get_string_const(node->name);

			file_printf(file, " node %2i %24s {", node_index, name);

			for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
			{
				unsigned long const *key_data = (unsigned long const *)((byte const *)keyframe_header + keyframe_header->translation_offset);
				t_time const *key_times = (t_time const *)((byte const *)keyframe_header + keyframe_header->translation_key_time_offset);
				unsigned long first_key_index = key_data[translation_node_index] >> KEYFRAME_KEY_COUNT_BITS;

				key_times += first_key_index;

				long key_count = key_data[translation_node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
				long key_index = find_key_index<t_time>(key_times, key_count, frame_index);
				unsigned long key_time = key_times[key_index];

				if (key_time == frame_index)
				{
					file_printf(file, "X");
				}
				else
				{
					file_printf(file, "-");
				}
			}

			file_printf(file, "}\r\n");
		}
	}

	if (prefix)
	{
		file_printf(file, prefix);
	}

	file_printf(file, "scale keys\r\n");

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (animation_data.node_contains_animated_scale_data((short)node_index))
		{
			scale_node_index++;

			if (prefix)
			{
				file_printf(file, prefix);
			}

			animation_graph_node const *node = graph->get_node(node_index);
			char const *name = string_id_get_string_const(node->name);

			file_printf(file, " node %2i %24s {", node_index, name);

			for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
			{
				unsigned long const *key_data = (unsigned long const *)((byte const *)keyframe_header + keyframe_header->scale_offset);
				t_time const *key_times = (t_time const *)((byte const *)keyframe_header + keyframe_header->scale_key_time_offset);
				unsigned long first_key_index = key_data[scale_node_index] >> KEYFRAME_KEY_COUNT_BITS;

				key_times += first_key_index;

				long key_count = key_data[scale_node_index] & MASK(KEYFRAME_KEY_COUNT_BITS);
				long key_index = find_key_index<t_time>(key_times, key_count, frame_index);
				unsigned long key_time = key_times[key_index];

				if (key_time == frame_index)
				{
					file_printf(file, "X");
				}
				else
				{
					file_printf(file, "-");
				}
			}

			file_printf(file, "}\r\n");
		}
	}

	file_printf(file, "\r\n");
}

static void write_animation_data(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *header, s_file_reference *file, char const *prefix)
{
	if (animation && header && file)
	{
		long codec = header->compression_type;

		if (g_codec_descriptions[codec].type == k_large_key_frame_codec || g_codec_descriptions[codec].type == k_small_key_frame_codec)
		{
			if (g_codec_descriptions[codec].time_value == k_keyframe_time_byte)
			{
				write_keys<byte>(graph, animation, header, file, prefix);
			}
			else if (g_codec_descriptions[codec].time_value == k_keyframe_time_word)
			{
				write_keys<word>(graph, animation, header, file, prefix);
			}
		}
	}

	if (animation && file)
	{
		write_static_data(graph, animation, file, prefix);
	}
}

static void write_animation(s_file_reference *file, c_model_animation_graph const *graph, c_model_animation const *animation)
{
	if (animation->contains_compressed_data())
	{
		c_animation_data animation_data;
		s_animation_codec_header const *header;

		animation->get_local_animation_data(&animation_data);
		header = (s_animation_codec_header const *)animation_data.get_compressed_data();
		file_printf(file, " %s\r\n", string_id_get_string_const(animation->name));

		real score = compute_codec_score(header->error_value, header->compression_rate);

		file_printf(file, " CODEC #%i '%s' ERROR= %.04f, RATE= %.04f, SCORE= %.04f\r\n", header->compression_type, g_codec_descriptions[header->compression_type].name, header->error_value, header->compression_rate, score);
		write_animation_data(graph, animation, header, file, "  ");
	}

	file_printf(file, "\r\n");
}

static void write_graph_keys(s_file_reference *file, long graph_index)
{
	if (graph_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(graph_index);
		long animation_count = graph->get_animation_count();

		file_printf(file, "%s\r\n", tag_get_name(graph_index));
		file_printf(file, " SIZE:%8d  NODES:%8d  ANIMATIONS:%8d\r\n", tag_size(graph_index), graph->get_node_count(), animation_count);

		for (long animation_index = 0; animation_index < animation_count; animation_index++)
		{
			c_model_animation const *animation = graph->get_local_animation(animation_index);

			file_printf(file, "%s\r\n", tag_get_name(graph_index));
			write_animation(file, graph, animation);
		}
	}
}

/* writes what the animations of one graph, or of all graphs that are loaded, consist of */
void animation_compression_write_statistics(long local_file, long graph_index)
{
	s_file_reference output_file;
	bool success = false;
	unsigned long error_code;

	if (!local_file)
	{
		create_report_file_reference(&output_file, "animation_compression_stats.txt");
	}
	else
	{
		file_reference_create_from_path(&output_file, "animation_compression_stats.txt", false);
	}

	success = file_create(&output_file);

	if (success)
	{
		success = file_open(&output_file, FLAG(_permission_write_bit), &error_code);

		if (success)
		{
			g_total_graphs = 0;
			g_total_nodes = 0;
			g_total_animations = 0;
			g_total_graph_size = 0;
			csmemset(&g_total_statistics, 0, sizeof(g_total_statistics));
			csmemset(g_codec_statistics, 0, sizeof(g_codec_statistics));

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "MODEL ANIMATION GRAPH DATA SIZES\r\n");
			file_printf(&output_file, "For each animation graph, we list out the contents of each animation.\r\n");
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "\r\n");

			if (graph_index == NONE)
			{
				tag_iterator iterator;
				long iterator_index;

				tag_iterator_new(&iterator, 'jmad');

				while (success && (iterator_index = tag_iterator_next(&iterator)) != NONE)
				{
					write_graph_statistics(&output_file, iterator_index);
				}
			}
			else
			{
				write_graph_statistics(&output_file, graph_index);
			}

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "GRAPH SUMMARY\r\n");
			file_printf(&output_file, "Final totals and stats for all model animation graphs\r\n");
			file_printf(&output_file, "% 100s GRAPHS:%8d  SIZE:%8d  NODES:%8d  ANIMATIONS:%8d\r\n", "SUMMARY", g_total_graphs, g_total_graph_size, g_total_nodes, g_total_animations);

			if (g_total_animations)
			{
				g_total_statistics.compression_rate /= g_total_animations;
			}

			write_separator(&output_file, " ");
			write_column_names(&output_file, " ");
			write_statistics(&output_file, "TOTALS", &g_total_statistics);
			write_separator(&output_file, " ");

			if (g_total_graph_size)
			{
				real movement = g_total_statistics.movement_size * 100.f / g_total_graph_size;
				real pill_offset = g_total_statistics.pill_offset_size * 100.f / g_total_graph_size;
				real static_flags = g_total_statistics.static_flags_size * 100.f / g_total_graph_size;
				real static_data = g_total_statistics.static_size * 100.f / g_total_graph_size;
				real animated_flags = g_total_statistics.animated_flags_size * 100.f / g_total_graph_size;
				real animated_data = g_total_statistics.animated_size * 100.f / g_total_graph_size;
				long overhead_size = g_total_graph_size - g_total_statistics.total_size;
				real graph_overhead = overhead_size * 100.f / g_total_graph_size;

				file_printf(&output_file, "% 100s", "PERCENTAGES");
				file_printf(&output_file, " Graph Overhead= %.02f%%  Movement=%.02f%%  Pill=%.02f%%  Static Flags=%.02f%%  Static Data=%.02f%%  Animated Flags=%.02f%%  Animated Data=%.02f%%", graph_overhead, movement, pill_offset, static_flags, static_data, animated_flags, animated_data);
				file_printf(&output_file, "\r\n");
			}

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "CODEC USAGE\r\n");
			file_printf(&output_file, "Summary of data used by each compression codec.\r\n");
			file_printf(&output_file, "\r\n");
			write_column_names(&output_file, "CODEC TOTALS");

			long codec;

			for (codec = 0; codec < k_total_animation_codecs; codec++)
			{
				char codec_title[255];

				csnzprintf(codec_title, sizeof(codec_title), "CODEC #%i %24s (%6d Animations)", codec, g_codec_descriptions[codec].name, g_codec_statistics[codec].animation_count);

				if (g_codec_statistics[codec].animation_count)
				{
					g_codec_statistics[codec].totals.compression_rate /= g_codec_statistics[codec].animation_count;
				}

				write_statistics(&output_file, codec_title, &g_codec_statistics[codec].totals);
			}

			file_printf(&output_file, "\r\n");

			for (codec = 0; codec < k_total_animation_codecs; codec++)
			{
				real rotation_ratio = 1.f;
				real translation_ratio = 1.f;
				real scale_ratio = 1.f;

				if (g_codec_statistics[codec].totals.animated_components[_orientation_component_rotation].frame_count)
				{
					rotation_ratio = (real)g_codec_statistics[codec].totals.animated_components[_orientation_component_rotation].key_count / g_codec_statistics[codec].totals.animated_components[_orientation_component_rotation].frame_count;
				}

				if (g_codec_statistics[codec].totals.animated_components[_orientation_component_translation].frame_count)
				{
					translation_ratio = (real)g_codec_statistics[codec].totals.animated_components[_orientation_component_translation].key_count / g_codec_statistics[codec].totals.animated_components[_orientation_component_translation].frame_count;
				}

				if (g_codec_statistics[codec].totals.animated_components[_orientation_component_scale].frame_count)
				{
					scale_ratio = (real)g_codec_statistics[codec].totals.animated_components[_orientation_component_scale].key_count / g_codec_statistics[codec].totals.animated_components[_orientation_component_scale].frame_count;
				}

				file_printf(&output_file, "CODEC #%i %24s AVERAGE KEY RATIOS  Rot:%.02f, Trs:%.02f, Scl:%.02f\r\n", codec, g_codec_descriptions[codec].name, rotation_ratio, translation_ratio, scale_ratio);
			}

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "CODEC COMPRESSION STATS\r\n");

			for (codec = 0; codec < k_total_animation_codecs; codec++)
			{
				if (g_codec_statistics[codec].animation_count)
				{
					g_codec_statistics[codec].error.average /= g_codec_statistics[codec].animation_count;
					g_codec_statistics[codec].rate.average /= g_codec_statistics[codec].animation_count;
					g_codec_statistics[codec].score.average /= g_codec_statistics[codec].animation_count;
				}

				file_printf(&output_file, "CODEC #%2i %s\r\n", codec, g_codec_descriptions[codec].name);
				file_printf(&output_file, "\tMin Error %.04f\r\n", g_codec_statistics[codec].error.minimum);
				file_printf(&output_file, "\tMax Error %.04f\r\n", g_codec_statistics[codec].error.maximum);
				file_printf(&output_file, "\tAvg Error %.04f\r\n", g_codec_statistics[codec].error.average);
				file_printf(&output_file, "\tMin Rate  %.04f\r\n", g_codec_statistics[codec].rate.minimum);
				file_printf(&output_file, "\tMax Rate  %.04f\r\n", g_codec_statistics[codec].rate.maximum);
				file_printf(&output_file, "\tAvg Rate  %.04f\r\n", g_codec_statistics[codec].rate.average);
				file_printf(&output_file, "\tMin Score %.04f\r\n", g_codec_statistics[codec].score.minimum);
				file_printf(&output_file, "\tMax Score %.04f\r\n", g_codec_statistics[codec].score.maximum);
				file_printf(&output_file, "\tAvg Score %.04f\r\n", g_codec_statistics[codec].score.average);
			}

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "PERFORMANCE\r\n");
			file_printf(&output_file, "How do we compare to raw data and the equivalent Halo-1 data\r\n");

			unsigned long raw_rotation = (g_total_statistics.static_components[_orientation_component_rotation].node_count + g_total_statistics.animated_components[_orientation_component_rotation].node_count) * g_total_statistics.frame_count * 8;
			unsigned long raw_translation = (g_total_statistics.static_components[_orientation_component_translation].node_count + g_total_statistics.animated_components[_orientation_component_translation].node_count) * g_total_statistics.frame_count * 12;
			unsigned long raw_scale = (g_total_statistics.static_components[_orientation_component_scale].node_count + g_total_statistics.animated_components[_orientation_component_scale].node_count) * g_total_statistics.frame_count * 4;
			unsigned long raw_size = raw_rotation + raw_translation + raw_scale;
			unsigned long halo1_rotation = (g_total_statistics.static_components[_orientation_component_rotation].frame_count + g_total_statistics.animated_components[_orientation_component_rotation].frame_count) * 8;
			unsigned long halo1_translation = (g_total_statistics.static_components[_orientation_component_translation].frame_count + g_total_statistics.animated_components[_orientation_component_translation].frame_count) * 12;
			unsigned long halo1_scale = (g_total_statistics.static_components[_orientation_component_scale].frame_count + g_total_statistics.animated_components[_orientation_component_scale].frame_count) * 4;
			unsigned long halo1_size = halo1_rotation + halo1_translation + halo1_scale;
			long halo2_size = g_total_statistics.static_size + g_total_statistics.animated_size;
			real raw_ratio = 0.f;
			real halo1_ratio = 0.f;

			if (raw_size)
			{
				raw_ratio = (real)halo2_size / raw_size;
			}

			if (halo1_size)
			{
				halo1_ratio = (real)halo2_size / halo1_size;
			}

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "THEORETIC RAW ORIENTATION DATA SIZES\r\n");
			file_printf(&output_file, "rotation %u\r\n", raw_rotation);
			file_printf(&output_file, "translation %u\r\n", raw_translation);
			file_printf(&output_file, "scale %u\r\n", raw_scale);
			file_printf(&output_file, "TOTAL %u\r\n", raw_size);
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "HALO-1 ORIENTATION DATA SIZES\r\n");
			file_printf(&output_file, "rotation %u\r\n", halo1_rotation);
			file_printf(&output_file, "translation %u\r\n", halo1_translation);
			file_printf(&output_file, "scale %u\r\n", halo1_scale);
			file_printf(&output_file, "TOTAL %u\r\n", halo1_size);
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "HALO-2 ORIENTATION DATA SIZES\r\n");
			file_printf(&output_file, "TOTAL %d\r\n", halo2_size);
			file_printf(&output_file, "Halo2/Raw %.02f\r\n", raw_ratio);
			file_printf(&output_file, "Halo2/Halo1 %.02f\r\n", halo1_ratio);

			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "\r\n");
			file_printf(&output_file, "KEY-FRAME COMPRESSION DUMP\r\n");
			file_printf(&output_file, "ASCII listing of all keyframes chosen for each animation\r\n");
			file_printf(&output_file, "\r\n");

			if (graph_index == NONE)
			{
				tag_iterator iterator;
				long iterator_index;

				tag_iterator_new(&iterator, 'jmad');

				while (success && (iterator_index = tag_iterator_next(&iterator)) != NONE)
				{
					write_graph_keys(&output_file, iterator_index);
				}
			}
			else
			{
				write_graph_keys(&output_file, graph_index);
			}

			file_close(&output_file);
		}
	}
}
