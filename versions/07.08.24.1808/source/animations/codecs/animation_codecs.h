#ifndef __ANIMATION_CODECS_H__
#define __ANIMATION_CODECS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_compute_orientations.h"

/* ---------- constants */

/* s_animation_codec_header.compression_type */
enum e_animation_codec_types
{
	_no_compression_codec = 0,
	_uncompressed_static_data_codec,
	_uncompressed_animated_data_codec,
	_8byte_quantized_rotation_only_codec,
	_8byte_byte_keyframe_quantized_everything,
	_8byte_word_keyframe_quantized_everything,
	_reverse_8byte_byte_keyframe_quantized_everything,
	_reverse_8byte_word_keyframe_quantized_everything,
	_blend_screen_codec,
	k_total_animation_codecs
};

enum e_animation_codec_decompression_types
{
	_whole_frame_decompression = 0,
	_subframe_decompression,
	k_total_codec_decompression_types
};

enum e_animation_codec_type
{
	k_single_frame_codec = 0,
	k_full_frame_codec,
	k_large_key_frame_codec,
#ifdef TAG_BUILD
	k_small_key_frame_codec
#endif
};

enum e_animation_codec_time_value
{
	k_keyframe_time_unused = 0,
	k_keyframe_time_byte,
	k_keyframe_time_word
};

/* ---------- forward declarations */

class c_model_animation;
class c_model_animation_graph;
template<typename t_type> struct array_template;

/* ---------- types */

/* only the tag builds compress animations */
#ifdef TAG_BUILD
typedef array_template<byte> animation_codec_buffer;
#else
typedef void animation_codec_buffer;
#endif

typedef bool (*codec_animation_compressor)(byte codec_index, c_model_animation_graph const *graph, c_model_animation *animation, animation_codec_buffer *compressed_data);

class c_codec_description
{
public:
	c_codec_description(char const *_name, e_animation_codec_type _type, e_animation_codec_time_value _time_value, codec_component_decompressor _rotation_decompressor, codec_component_decompressor _translation_decompressor, codec_component_decompressor _scale_decompressor, codec_component_decompressor _rotation_subframe_decompressor, codec_component_decompressor _translation_subframe_decompressor, codec_component_decompressor _scale_subframe_decompressor, codec_animation_compressor _compressor);

	char const *name;
	e_animation_codec_type type;
	e_animation_codec_time_value time_value;
	s_codec_component_decompressor_set decompression_set[k_total_codec_decompression_types];
	codec_animation_compressor compressor;
};

/* ---------- prototypes */

void codec_system_decompress_subframe_rotation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
void codec_system_decompress_rotation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
void codec_system_decompress_subframe_translation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
void codec_system_decompress_translation_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
void codec_system_decompress_subframe_scale_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
void codec_system_decompress_scale_component(s_animation_codec_header const *compression_header, unsigned long node_index, unsigned long frame_index_a, unsigned long frame_index_b, real weight_a, real weight_b, real_orientation *output);
c_codec_description const *get_codec_description(long type);

#ifdef TAG_BUILD
bool compress_animation(long graph_index, c_model_animation *animation, long compression_setting);
real compute_codec_score(real error_value, real compression_rate);
void decompress_node_orientation(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *compression_header, long node_index, unsigned long frame_index, real_orientation *orientation);
void decompress_node_orientation_to_root(c_model_animation_graph const *graph, c_model_animation const *animation, s_animation_codec_header const *compression_header, long node_index, unsigned long frame_index, real_orientation *orientation);
#endif

/* ---------- globals */

extern c_codec_description g_codec_descriptions[k_total_animation_codecs];

#endif // __ANIMATION_CODECS_H__
