/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compression_stats.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/fullframe_codec_template.h"
#include "animations/codecs/keyframe_codec_template.h"
#include "animations/codecs/uncompressed_animated_data_codec.h"
#include "animations/codecs/uncompressed_static_data_codec.h"
#include "math/integer_math.h"
#include "memory/array.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\animations\\codecs\\animation_codecs.cpp"

/* ---------- types */

typedef c_fullframe_codec_template<c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_quantized_rotation_codec;
typedef c_fullframe_codec_template<c_raw_data_wrapper<real_quaternion>, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_blend_screen_codec;
typedef c_keyframe_codec_template<byte, c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_byte_keyframe_codec;
typedef c_keyframe_codec_template<word, c_quantized_quaternion_8byte, c_raw_data_wrapper<real_point3d>, c_raw_data_wrapper<real> > c_word_keyframe_codec;

/* ---------- prototypes */

static inline bool unsupported_animation_compressor(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data);

#ifdef TAG_BUILD
static bool compress_animation_with_codec(long codec, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data);
static real compute_compression_rate(c_model_animation const *animation, array_template<byte> const *compressed_data);
static real compute_compression_error(c_model_animation_graph const *graph, c_model_animation const *animation, array_template<byte> const *compressed_data);
#endif

/* ---------- globals */

/* indexed by e_animation_codec_types */
c_codec_description g_codec_descriptions[k_total_animation_codecs] =
{
	c_codec_description("_no_compression_codec", k_full_frame_codec, k_keyframe_time_unused,
		NULL, NULL, NULL,
		NULL, NULL, NULL,
		unsupported_animation_compressor),
	c_codec_description("_uncompressed_static_data_codec", k_single_frame_codec, k_keyframe_time_unused,
		c_uncompressed_static_data_codec::fast_decompress_rotation, c_uncompressed_static_data_codec::fast_decompress_translation, c_uncompressed_static_data_codec::fast_decompress_scale,
		c_uncompressed_static_data_codec::decompress_rotation, c_uncompressed_static_data_codec::decompress_translation, c_uncompressed_static_data_codec::decompress_scale,
		unsupported_animation_compressor),
	c_codec_description("_uncompressed_animated_data_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_uncompressed_animated_data_codec::fast_decompress_rotation, c_uncompressed_animated_data_codec::fast_decompress_translation, c_uncompressed_animated_data_codec::fast_decompress_scale,
		c_uncompressed_animated_data_codec::decompress_rotation, c_uncompressed_animated_data_codec::decompress_translation, c_uncompressed_animated_data_codec::decompress_scale,
		unsupported_animation_compressor),
	c_codec_description("_8byte_quantized_rotation_only_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_quantized_rotation_codec::fast_decompress_rotation, c_quantized_rotation_codec::fast_decompress_translation, c_quantized_rotation_codec::fast_decompress_scale,
		c_quantized_rotation_codec::decompress_rotation, c_quantized_rotation_codec::decompress_translation, c_quantized_rotation_codec::decompress_scale,
		c_quantized_rotation_codec::compress_animation),
	c_codec_description("byte_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_byte,
		c_byte_keyframe_codec::fast_decompress_rotation, c_byte_keyframe_codec::fast_decompress_translation, c_byte_keyframe_codec::fast_decompress_scale,
		c_byte_keyframe_codec::decompress_rotation, c_byte_keyframe_codec::decompress_translation, c_byte_keyframe_codec::decompress_scale,
		c_byte_keyframe_codec::forward_keyfinder_compress_animation),
	c_codec_description("word_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_word,
		c_word_keyframe_codec::fast_decompress_rotation, c_word_keyframe_codec::fast_decompress_translation, c_word_keyframe_codec::fast_decompress_scale,
		c_word_keyframe_codec::decompress_rotation, c_word_keyframe_codec::decompress_translation, c_word_keyframe_codec::decompress_scale,
		c_word_keyframe_codec::forward_keyfinder_compress_animation),
	c_codec_description("reverse_byte_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_byte,
		c_byte_keyframe_codec::fast_decompress_rotation, c_byte_keyframe_codec::fast_decompress_translation, c_byte_keyframe_codec::fast_decompress_scale,
		c_byte_keyframe_codec::decompress_rotation, c_byte_keyframe_codec::decompress_translation, c_byte_keyframe_codec::decompress_scale,
		c_byte_keyframe_codec::reverse_keyfinder_compress_animation),
	c_codec_description("reverse_word_keyframe_lightly_quantized", k_large_key_frame_codec, k_keyframe_time_word,
		c_word_keyframe_codec::fast_decompress_rotation, c_word_keyframe_codec::fast_decompress_translation, c_word_keyframe_codec::fast_decompress_scale,
		c_word_keyframe_codec::decompress_rotation, c_word_keyframe_codec::decompress_translation, c_word_keyframe_codec::decompress_scale,
		c_word_keyframe_codec::reverse_keyfinder_compress_animation),
	c_codec_description("_blend_screen_codec", k_full_frame_codec, k_keyframe_time_unused,
		c_blend_screen_codec::fast_decompress_rotation, c_blend_screen_codec::fast_decompress_translation, c_blend_screen_codec::fast_decompress_scale,
		c_blend_screen_codec::decompress_rotation, c_blend_screen_codec::decompress_translation, c_blend_screen_codec::decompress_scale,
		c_blend_screen_codec::compress_animation)
};

/* ---------- public code */

c_codec_description::c_codec_description(char const *_name, e_animation_codec_type _type, e_animation_codec_time_value _time_value, codec_component_decompressor _rotation_decompressor, codec_component_decompressor _translation_decompressor, codec_component_decompressor _scale_decompressor, codec_component_decompressor _rotation_subframe_decompressor, codec_component_decompressor _translation_subframe_decompressor, codec_component_decompressor _scale_subframe_decompressor, codec_animation_compressor _compressor)
{
	name = _name;
	type = _type;
	time_value = _time_value;
	decompression_set[_whole_frame_decompression].component[_orientation_component_rotation] = _rotation_decompressor;
	decompression_set[_whole_frame_decompression].component[_orientation_component_translation] = _translation_decompressor;
	decompression_set[_whole_frame_decompression].component[_orientation_component_scale] = _scale_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_rotation] = _rotation_subframe_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_translation] = _translation_subframe_decompressor;
	decompression_set[_subframe_decompression].component[_orientation_component_scale] = _scale_subframe_decompressor;
	compressor = _compressor;
}

#ifdef TAG_BUILD
/* tries every codec that the animation can have, and keeps the one that is the best for the setting */
bool compress_animation(long graph_index, c_model_animation *animation, long compression_setting)
{
	c_model_animation_graph const *graph = c_model_animation_graph::get(graph_index);

	compression_setting = PIN(compression_setting, 0, k_total_animation_compression_settings - 1);

	array_template<byte> compressed_buffer[k_total_animation_codecs];
	bool success = false;

	if (animation->get_uncompressed_data_size())
	{
		real best_large_keyframe_score = FLT_MAX;
		real best_small_keyframe_score = FLT_MAX;
		real best_fullframe_score = FLT_MAX;
		real best_overall_score = FLT_MAX;
		real best_compression_rate = FLT_MAX;
		real best_error = FLT_MAX;
		long best_large_keyframe_codec = NONE;
		long best_small_keyframe_codec = NONE;
		long best_fullframe_codec = NONE;
		long best_overall_scoring_codec = NONE;
		long best_compressing_codec = NONE;
		long best_accuracy_codec = NONE;
		char file_name[512];

		csnzprintf(file_name, sizeof(file_name), "%s_%s", tag_get_name(graph_index), string_id_get_string_const(animation->name));
		animation_compression_log_begin(file_name);
		animation_compression_log_printf("\r\n");
		animation_compression_log_printf("\r\n");
		animation_compression_log_printf("COMPRESSING %s\r\n", string_id_get_string_const(animation->name));

		for (long codec = 0; codec < k_total_animation_codecs; codec++)
		{
			if ((codec == _blend_screen_codec && animation->blend_screen_index != NONE) || (codec != _blend_screen_codec && animation->blend_screen_index == NONE))
			{
				animation_compression_log_printf("\r\n");
				animation_compression_log_printf("codec #%2i\r\n", codec);

				if (compress_animation_with_codec(codec, graph, animation, &compressed_buffer[codec]))
				{
					s_animation_codec_header *header = (s_animation_codec_header *)compressed_buffer[codec].get_elements();

					if (header)
					{
						header->compression_type = (byte)codec;
						header->error_value = compute_compression_error(graph, animation, &compressed_buffer[codec]);
						header->compression_rate = compute_compression_rate(animation, &compressed_buffer[codec]);

						real score = compute_codec_score(header->error_value, header->compression_rate);

						animation_compression_log_printf("  Codec #%2i Completed\r\n", codec);
						animation_compression_log_printf("  error %.04f\r\n", header->error_value);
						animation_compression_log_printf("  rate  %.04f\r\n", header->compression_rate);
						animation_compression_log_printf("  score %.04f\r\n", score);
						animation_compression_log_printf("  ********************\r\n");

						if (score <= best_overall_score)
						{
							best_overall_score = score;
							best_overall_scoring_codec = codec;
						}

						if (header->compression_rate <= best_compression_rate)
						{
							best_compression_rate = header->compression_rate;
							best_compressing_codec = codec;
						}

						if (header->error_value <= best_error)
						{
							best_error = header->error_value;
							best_accuracy_codec = codec;
						}

						if (g_codec_descriptions[codec].type == k_full_frame_codec)
						{
							if (score <= best_fullframe_score)
							{
								best_fullframe_score = score;
								best_fullframe_codec = codec;
							}
						}
						else if (g_codec_descriptions[codec].type == k_large_key_frame_codec)
						{
							if (score <= best_large_keyframe_score)
							{
								best_large_keyframe_score = score;
								best_large_keyframe_codec = codec;
							}
						}
						else if (g_codec_descriptions[codec].type == k_small_key_frame_codec)
						{
							if (score <= best_small_keyframe_score)
							{
								best_small_keyframe_score = score;
								best_small_keyframe_codec = codec;
							}
						}
					}
				}
				else
				{
					animation_compression_log_printf("...failed\r\n");
				}
			}
		}

		match_assert(THIS_FILE, 436, best_accuracy_codec!= NONE && best_compressing_codec!=NONE && best_overall_scoring_codec!=NONE);

		if (compression_setting == _animation_compression_best_fullframe)
		{
			if (best_fullframe_codec)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_fullframe_codec]);
			}

			if (!success)
			{
				compression_setting = _animation_compression_best_score;
			}
		}
		else if (compression_setting == _animation_compression_best_large_keyframe)
		{
			if (best_large_keyframe_codec)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_large_keyframe_codec]);
			}

			if (!success)
			{
				compression_setting = _animation_compression_best_score;
			}
		}
		else if (compression_setting == _animation_compression_best_small_keyframe)
		{
			if (best_small_keyframe_codec)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_small_keyframe_codec]);
			}

			if (!success)
			{
				compression_setting = _animation_compression_best_score;
			}
		}

		if (!success)
		{
			if (compression_setting == _animation_compression_best_accuracy)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_accuracy_codec]);
			}
			else if (compression_setting == _animation_compression_best_compression)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_compressing_codec]);
			}
			else if (compression_setting == _animation_compression_best_score)
			{
				success = animation->set_compressed_data((dynamic_array const *)&compressed_buffer[best_overall_scoring_codec]);
			}

			if (!success)
			{
				animation->remove_compressed_data();
			}
		}

		animation_compression_log_animation(graph, animation);
		animation_compression_log_end();
	}

	animation->current_compression_setting = (char)compression_setting;

	return success;
}

real compute_codec_score(real error_value, real compression_rate)
{
	return compression_rate * 10.0f + error_value;
}
#endif

void codec_system_decompress_subframe_rotation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 557, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 558, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_b;
	g_settings.subframe_time = weight_b;
	g_workspace.rotation_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_subframe_decompression].component[_orientation_component_rotation]();
}

void codec_system_decompress_rotation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 581, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 582, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_a;
	g_settings.subframe_time = 0.0f;
	g_workspace.rotation_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_whole_frame_decompression].component[_orientation_component_rotation]();
}

void codec_system_decompress_subframe_translation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 605, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 606, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_b;
	g_settings.subframe_time = weight_b;
	g_workspace.translation_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_subframe_decompression].component[_orientation_component_translation]();
}

void codec_system_decompress_translation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 629, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 630, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_a;
	g_settings.subframe_time = 0.0f;
	g_workspace.translation_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_whole_frame_decompression].component[_orientation_component_translation]();
}

void codec_system_decompress_subframe_scale_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 653, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 654, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_b;
	g_settings.subframe_time = weight_b;
	g_workspace.scale_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_subframe_decompression].component[_orientation_component_scale]();
}

void codec_system_decompress_scale_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output)
{
	match_assert(THIS_FILE, 678, compression_header->compression_type>=0);
	match_assert(THIS_FILE, 679, compression_header->compression_type<k_total_animation_codecs);

	g_settings.data_header = compression_header;
	g_settings.frame_index_a = frame_index_a;
	g_settings.frame_index_b = frame_index_a;
	g_settings.subframe_time = 0.0f;
	g_workspace.scale_node_index = node_index;
	g_workspace.output = output;
	g_codec_descriptions[compression_header->compression_type].decompression_set[_whole_frame_decompression].component[_orientation_component_scale]();
}

#ifdef TAG_BUILD
/* the orientation of one node; what the animation does not move stays as it is without an animation */
void decompress_node_orientation(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *compression_header, long node_index, unsigned long frame_index, real_orientation *orientation)
{
	c_animation_data animation_data;

	animation->get_local_animation_data(&animation_data);

	unsigned long rotation_index = bit_vector_count_bits(animation_data.get_animated_rotation_flags(), node_index + 1) - 1;
	unsigned long translation_index = bit_vector_count_bits(animation_data.get_animated_translation_flags(), node_index + 1) - 1;
	unsigned long scale_index = bit_vector_count_bits(animation_data.get_animated_scale_flags(), node_index + 1) - 1;

	*orientation = *global_identity_orientation;

	if (animation_data.node_contains_animated_rotation_data((short)node_index))
	{
		codec_system_decompress_rotation_component(compression_header, rotation_index, frame_index, frame_index, 1.0f, 0.0f, orientation);
	}

	if (animation_data.node_contains_animated_translation_data((short)node_index))
	{
		codec_system_decompress_translation_component(compression_header, translation_index, frame_index, frame_index, 1.0f, 0.0f, orientation);
	}

	if (animation_data.node_contains_animated_scale_data((short)node_index))
	{
		codec_system_decompress_scale_component(compression_header, scale_index, frame_index, frame_index, 1.0f, 0.0f, orientation);
	}
}

/* gives an orientation, which is relative to a node's parent, the orientations of all parents */
void decompress_node_orientation_to_root(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *compression_header, long node_index, unsigned long frame_index, real_orientation *orientation)
{
	for (long parent_node_index = graph->get_node(node_index)->parent_node_index; parent_node_index != NONE; parent_node_index = graph->get_node(parent_node_index)->parent_node_index)
	{
		real_orientation parent_orientation;

		decompress_node_orientation(graph, animation, compression_header, parent_node_index, frame_index, &parent_orientation);
		orientations_multiply(&parent_orientation, orientation, orientation);
		quaternion_normalize(&orientation->rotation);
	}
}
#endif

c_codec_description const *get_codec_description(long type)
{
	match_assert(THIS_FILE, 768, type>=0 && type<k_total_animation_codecs);

	return &g_codec_descriptions[type];
}

/* ---------- private code */

static inline bool unsupported_animation_compressor(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data)
{
	return false;
}

#ifdef TAG_BUILD
static bool compress_animation_with_codec(long codec, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data)
{
	match_assert(THIS_FILE, 188, codec>=0);
	match_assert(THIS_FILE, 189, codec<k_total_animation_codecs);
	match_assert(THIS_FILE, 190, g_codec_descriptions[codec].compressor != 0);

	return g_codec_descriptions[codec].compressor((byte)codec, graph, animation, compressed_data);
}

static real compute_compression_rate(c_model_animation const *animation, array_template<byte> const *compressed_data)
{
	real compressed_size = (real)compressed_data->count;

	return compressed_size / animation->get_uncompressed_data_size();
}

/* the largest distance of a node's bounds from the place where they are without compression */
static real compute_compression_error(c_model_animation_graph const *graph, c_model_animation const *animation, array_template<byte> const *compressed_data)
{
	static real_orientation original_orientations[k_max_nodes_per_animation];
	static real_orientation compressed_orientations[k_max_nodes_per_animation];

	c_animation_data animation_data;

	animation->get_local_animation_data(&animation_data);

	s_animation_codec_header const *original_header = (s_animation_codec_header const *)animation_data.get_uncompressed_data();
	s_animation_codec_header const *compressed_header = (s_animation_codec_header const *)compressed_data->get_elements();
	real error_squared = 0.0f;

	if (compressed_data->count)
	{
		for (unsigned long frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			unsigned long node_index;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				original_orientations[node_index] = *global_identity_orientation;
				compressed_orientations[node_index] = *global_identity_orientation;

				s_additional_node_data const *additional_node_data = graph->get_additional_node_data(node_index);

				if (additional_node_data)
				{
					original_orientations[node_index] = additional_node_data->default_orientation;
					compressed_orientations[node_index] = additional_node_data->default_orientation;
				}
			}

			if (animation_data.contains_default_data())
			{
				compute_default_node_orientations_from_buffer(animation, &animation_data, (s_animation_codec_header const *)animation_data.get_default_data(), frame_index, animation->node_count, original_orientations);
				compute_default_node_orientations_from_buffer(animation, &animation_data, (s_animation_codec_header const *)animation_data.get_default_data(), frame_index, animation->node_count, compressed_orientations);
			}

			compute_base_node_orientations_from_buffer(animation, &animation_data, original_header, frame_index, animation->node_count, original_orientations);
			compute_base_node_orientations_from_buffer(animation, &animation_data, compressed_header, frame_index, animation->node_count, compressed_orientations);

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				animation_graph_node const *node = graph->get_node(node_index);

				if (node->parent_node_index != NONE)
				{
					match_assert(THIS_FILE, 287, node->parent_node_index<node_index);

					orientations_multiply(&original_orientations[node->parent_node_index], &original_orientations[node_index], &original_orientations[node_index]);
					orientations_multiply(&compressed_orientations[node->parent_node_index], &compressed_orientations[node_index], &compressed_orientations[node_index]);
				}

				real node_error_squared = compute_node_error_squared(graph, node_index, &original_orientations[node_index], &compressed_orientations[node_index]);

				error_squared = MAX(error_squared, node_error_squared);
			}
		}
	}

	if (error_squared != 0.0f)
	{
		error_squared = square_root(error_squared);
	}

	return error_squared;
}
#endif
