/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/particle_definition_interface.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#ifdef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "render/render_layers.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/pixel_shader_processing/pixel_shader_parser.h"
#include "shaders/pixel_shader_processing/xbox_pixel_shader.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shaders.h"
#include "shaders/xbox_shader_states.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\shaders\\shader_postprocess_definitions.cpp"

enum
{
	_shader_extern_shader_flag = FLAG(_shader_extern_dependency_shader),
	_shader_extern_object_flag = FLAG(_shader_extern_dependency_object),
	_shader_extern_light_flag = FLAG(_shader_extern_dependency_light),
	_shader_extern_object_lighting_flag = FLAG(_shader_extern_dependency_object_lighting),
	_shader_extern_view_flag = FLAG(_shader_extern_dependency_view)
};

#ifdef TAG_BUILD

#define KILO 1024

static real const k_natural_log_2 = 0.6931472f;

/* A line of the source of a pixel shader, see read_pixel_shader_code_line. */
enum e_pixel_shader_code_line
{
	_pixel_shader_code_line_switch = 0,
	_pixel_shader_code_line_case,
	_pixel_shader_code_line_end_switch,
	_pixel_shader_code_line_define_register_pointer,
	_pixel_shader_code_line_set_register_pointer,
	_pixel_shader_code_line_force_fragmented,
	_pixel_shader_code_line_comment,
	_pixel_shader_code_line_code,
	_pixel_shader_code_line_end,
	k_pixel_shader_code_line_count
};

/* s_shader_pass_constant.register_bank */
enum e_shader_vertex_constant_bank
{
	_shader_vertex_constant_bank_vn = 0,
	_shader_vertex_constant_bank_cn,
	k_shader_vertex_constant_bank_count
};

/* What the parameter of a bitmap changes, see s_shader_bitmap_transform. */
enum e_shader_bitmap_transform_type
{
	_shader_bitmap_transform_type_bitmap_index = 0,
	_shader_bitmap_transform_type_scale_x,
	_shader_bitmap_transform_type_scale_y,
	_shader_bitmap_transform_type_scale_z,
	_shader_bitmap_transform_type_translation_x,
	_shader_bitmap_transform_type_translation_y,
	_shader_bitmap_transform_type_translation_z,
	_shader_bitmap_transform_type_rotation_angle,
	_shader_bitmap_transform_type_rotation_axis_x,
	_shader_bitmap_transform_type_rotation_axis_y,
	k_shader_bitmap_transform_type_count
};

/* s_shader_pass_parameter.flags */
enum
{
	_shader_pass_parameter_no_bitmap_lod_bit = 0
};

/* s_shader_postprocess_bitmap.flags */
enum
{
	_shader_postprocess_bitmap_no_lod_bit = 0
};

/* s_texture.flags and s_shader_pass_postprocess_texture_new.flags */
enum
{
	_shader_postprocess_texture_scales_vertex_constant_bit = 1
};

/* s_pixel_shader_permutation.flags and s_pixel_shader_permutation_new.flags */
enum
{
	_pixel_shader_permutation_has_final_combiner_bit = 0
};

enum
{
	k_tag_block_index_start_bits = 9,
	k_tag_block_index_count_bits = 7,

	k_number_of_shader_animation_property_types = k_shader_animation_type_count,

	/* s_pixel_shader_constant.combiner_index */
	_shader_pass_pixel_shader_register_bank_final_combiner = 8,

	/* s_pixel_shader_constant.flags */
	_pixel_shader_constant_scale_bias_bit = 0,

	k_maximum_pixel_shader_enum_values = 1024,
	k_maximum_pixel_shader_fragments = 16
};

#endif // TAG_BUILD

/* ---------- types */

struct s_shader_extern_definition
{
	byte global_extern_index;
	byte parameter_type;
	char remapped_extern_index;
	long dynamic;
	byte dependency_flags;
	bool vector;
};

#ifdef TAG_BUILD

/* A table that the default of a texture comes from when the game supplies it; NONE: the shader says it. */
struct s_shader_texture_extern_definition
{
	bool dynamic;
	long address_mode;
	long min_filter;
	long mag_filter;
	long mip_filter;
};

/* How a parameter changes a bitmap, by e_shader_bitmap_transform_type. */
union s_shader_bitmap_transform
{
	real n[k_shader_bitmap_transform_type_count];

	struct
	{
		real bitmap_index;
		real_vector3d scale;
		real_vector3d translation;
		real rotation_angle;
		real rotation_axis_x;
		real rotation_axis_y;
	};
};

struct s_pixel_shader_register_ptr
{
	char index;
	byte register_data;
};

struct s_shader_postprocess_bitmap_parameter
{
	string_id parameter_name;
	long bitmap_group_index;
};

/* Makes the postprocessed shaders of before, which nothing uses any more. */
class c_shader_postprocess_builder
{
public:
	c_shader_postprocess_builder(void);
	~c_shader_postprocess_builder(void);

	bool build_shader(s_shader_postprocess_level_of_detail *level_of_detail, s_shader_postprocess_implementation *implementation, char const *name);
	bool build_pass(s_shader_pass_postprocess_implementation *pass_implementation, char const *name);
	void clear(void);
	void initialize(tag_block const *pass_parameters, s_shader_pass_implementation const *source_implementation, tag_block const *shader_parameters, tag_block const *template_categories);

private:
	bool build_gpu_state(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *gpu_state_reference, bool dynamic, bool from_shader);
	bool build_implementation(s_shader_postprocess_level_of_detail *level_of_detail, s_shader_postprocess_implementation *implementation, s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state);
	bool build_pass_implementation(s_shader_pass_postprocess_implementation *pass_implementation);
	void add_pass_parameters(tag_block const *pass_parameters);
	void add_shader_parameters(tag_block const *shader_parameters);
	void add_template_parameters(tag_block const *template_categories);

	bool build_render_states(void);
	bool build_texture_stage_states(void);
	bool build_textures(void);
	bool build_vertex_shader_constants(void);
	bool build_shader_parameters(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state);
	void build_values(void);
	void build_colors(void);
	void build_bitmaps(void);
	void build_constant_vertex_shader_constants(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state);
	bool build_externs(void);
	bool build_vertex_shader(void);
	bool build_pixel_shader(void);
	void get_parameter_values(s_shader_bitmap_transform *bitmap_transforms, real *values, real_rgb_color *colors) const;
	void evaluate_vertex_shader_constant(s_vertex_shader_constant const *constant, s_shader_bitmap_transform const *bitmap_transforms, real const *values, real_rgb_color const *colors, real_vector4d *result) const;
	bool build_pixel_shader_texture_modes(void);
	bool build_pixel_shader_combiners(void);
	bool build_default_render_states(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *volatile_state, s_shader_gpu_state_reference *default_state) const;
	real get_value(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *value_parameter) const;
	void get_color(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *color_parameter, real_rgb_color *color) const;
	long get_bitmap(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *bitmap_parameter) const;
	bool animation_property_allowed(long animation_property_type, s_shader_template_parameter const *shader_template_parameter) const;
	long get_bitmap_transform_type(long animation_property_type) const;
	real get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const;
	bool bitmap_is_dynamic(long texture_index) const;
	bool parameter_is_dynamic(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter) const;

	void add_render_state(byte state_index, unsigned long value);
	void add_texture_stage_state(word stage_index, byte state_index, unsigned long value);
	void add_render_state_parameter(word constant, string_id parameter_name);
	void add_texture_stage_state_parameter(byte stage_index, word constant, string_id parameter_name);
	void add_texture(word stage_index, char parameter_index, short extern_index);
	void add_vn_constant(word register_index, short parameter_index, word component_mask, short scale_by_texture_stage);
	void add_cn_constant(word register_index, short parameter_index, word component_mask, short scale_by_texture_stage);
	void add_bitmap_transform(char parameter_index, byte bitmap_transform_index, real value);
	void build_extern_list(array_template<s_shader_pass_parameter> const *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const;

	s_shader_pass_parameter *get_value_parameter(string_id name);
	s_shader_pass_parameter *get_color_parameter(string_id name);
	s_shader_pass_parameter *get_switch_parameter(string_id name);
	s_shader_pass_parameter *get_bitmap_parameter(string_id name);
	short find_parameter(array_template<s_shader_pass_parameter> const *parameters, string_id name) const;
	short find_value_parameter(string_id name) const;
	short find_color_parameter(string_id name) const;
	short find_switch_parameter(string_id name) const;
	short find_bitmap_parameter(string_id name) const;
	short find_parameter(array_template<s_shader_pass_parameter> const *parameters, char const *name) const;
	short find_value_parameter(char const *name) const;
	short find_color_parameter(char const *name) const;
	short find_switch_parameter(char const *name) const;
	short find_bitmap_parameter(char const *name) const;
	s_shader_parameter const *get_shader_parameter(string_id name) const;
	s_shader_parameter const *get_shader_parameter(string_id name, long type) const;
	s_shader_template_parameter const *get_template_parameter(string_id name) const;
	s_shader_template_parameter const *get_template_parameter(string_id name, long type) const;

	bool extern_is_dynamic(word extern_index) const;
	bool extern_depends_on_shader(word extern_index) const;
	word get_extern_type(word extern_index) const;
	word get_remapped_extern_index(word extern_index) const;

	array_template<s_shader_parameter> m_shader_parameters;
	array_template<s_shader_template_parameter> m_shader_template_parameters;
	array_template<s_shader_pass_parameter> m_value_parameters;
	array_template<s_shader_pass_parameter> m_color_parameters;
	array_template<s_shader_pass_parameter> m_bitmap_parameters;
	array_template<s_shader_pass_parameter> m_switch_parameters;

	/* which states and constants build_gpu_state is adding: those that change while the game runs, those that a shader says */
	bool m_dynamic;
	bool m_from_shader;

	char const *m_name;
	s_shader_pass_implementation const *m_source_implementation;
	s_shader_pass_postprocess_implementation *m_pass_postprocess_implementation;
	s_shader_postprocess_level_of_detail *m_level_of_detail;
	s_shader_postprocess_implementation *m_shader_implementation;
	s_shader_gpu_state *m_gpu_state;
	s_shader_gpu_state_reference *m_gpu_state_reference;

	/* the parameters that change while the game runs */
	unsigned long m_dynamic_value_flags;
	unsigned long m_dynamic_color_flags;
	unsigned long m_dynamic_bitmap_flags;
};

/* Makes the postprocessed shaders, templates and passes that the game draws with. */
class c_shader_postprocess_builder_new
{
public:
	c_shader_postprocess_builder_new(void);
	~c_shader_postprocess_builder_new(void);

	void initialize(s_shader_pass_definition *pass_definition, tag_block const *pass_parameters, tag_block const *shader_parameters, s_shader_template_definition const *shader_template);
	bool build_shader(s_shader_postprocess_definition_new *shader, s_shader_template_definition const *shader_template, char const *name);
	bool build_template(s_shader_template_definition *shader_template, char const *name);
	bool build_pass(char const *name);

private:
	void clear(void);
	void add_pass_parameters(tag_block const *pass_parameters);
	void add_shader_parameters(tag_block const *shader_parameters);
	void add_template_parameters(s_shader_template_definition const *shader_template);
	void build_constant_lists(s_shader_template_definition const *shader_template);
	void build_shader_levels_of_detail(s_shader_postprocess_definition_new *shader, s_shader_template_definition const *shader_template);
	void build_overlays(s_shader_postprocess_definition_new *shader);
	void initialize_pass_implementation(s_shader_pass_postprocess_implementation_new *implementation) const;

	bool bitmap_is_dynamic(long texture_index) const;
	bool build_render_states(void);
	bool build_texture_states(void);
	bool build_textures(void);
	bool build_vertex_shader(void);
	bool build_pixel_shader(void);
	bool build_vertex_shader_constants(void);
	bool build_default_render_states(void);
	bool build_pixel_shader_texture_modes(void);
	bool build_pixel_shader_combiners(void);
	void evaluate_constant(s_shader_pass_postprocess_constant_new const *constant, real_vector4d *result) const;
	void evaluate_bitmap(s_shader_postprocess_bitmap_parameter const *parameter, s_shader_postprocess_bitmap_new *bitmap) const;
	real evaluate_value(string_id name) const;
	void evaluate_color(string_id name, real_rgb_color *color) const;
	void evaluate_bitmap_transform(string_id name, s_shader_bitmap_transform *bitmap_transform) const;

	bool animation_property_allowed(long animation_property_type, s_shader_template_parameter const *shader_template_parameter) const;
	long get_bitmap_transform_type(long animation_property_type) const;
	real get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const;
	bool parameter_is_dynamic(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter) const;
	string_id get_property_parameter_name(s_shader_template_definition const *shader_template, long property_type) const;

	void add_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, s_shader_animation_property const *animation_property) const;
	void add_constant_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, short type, real value) const;
	void add_constant_value_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, real value) const;
	void add_constant_color_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, unsigned long color) const;
	void add_render_state(byte state_index, unsigned long value);
	void add_texture_stage_state(word stage_index, byte state_index, unsigned long value);
	void add_render_state_parameter(word constant, string_id parameter_name);
	void add_texture_state_parameter(byte stage_index, word constant, string_id parameter_name);
	void add_texture(word stage_index, char parameter_index, short extern_index);
	bool add_pixel_constant(string_id parameter_name, s_shader_constant_info const *constant);
	bool add_vertex_constant(string_id parameter_name, s_shader_constant_info const *constant);
	void add_bitmap_transform(char parameter_index, byte bitmap_transform_index, real value);
	void build_extern_list(array_template<s_shader_pass_parameter> const *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const;
	s_shader_postprocess_implementation_new *get_implementation(s_shader_postprocess_definition_new *shader, long level_of_detail, long layer, long pass, long implementation) const;

	s_shader_pass_parameter *get_pass_parameter(string_id name);
	short find_parameter(array_template<s_shader_pass_parameter> const *parameters, string_id name) const;
	short find_pass_parameter(string_id name) const;
	short find_bitmap_parameter(string_id name) const;
	short find_parameter(array_template<s_shader_pass_parameter> const *parameters, char const *name) const;
	short find_pass_parameter(char const *name) const;
	s_shader_parameter const *get_shader_parameter(string_id name) const;
	s_shader_parameter const *get_shader_parameter(string_id name, long type) const;
	s_shader_template_parameter const *get_template_parameter(string_id name) const;
	s_shader_template_parameter const *get_template_parameter(string_id name, long type) const;
	long find_template_parameter(string_id name) const;
	long find_bitmap(string_id name) const;
	long find_constant(array_template<s_shader_pass_postprocess_constant_new> const *constants, string_id parameter_name, long component_mask, long function_index, long scale_by_texture_stage) const;
	long find_pixel_constant(string_id parameter_name, long component_mask, long function_index) const;
	long find_vertex_constant(string_id parameter_name, long component_mask, long scale_by_texture_stage) const;
	long find_overlay(s_shader_postprocess_definition_new const *shader, c_function_definition const *function, string_id input_name, string_id range_name, real time_period) const;
	long find_constant_overlay(s_shader_postprocess_definition_new const *shader, real value) const;
	long find_animated_parameter(string_id name) const;
	long find_or_add_animated_parameter(string_id name);

	bool extern_is_dynamic(word extern_index) const;
	bool extern_depends_on_shader(word extern_index) const;
	word get_extern_type(word extern_index) const;
	word get_remapped_extern_index(word extern_index) const;

	array_template<s_shader_parameter> m_shader_parameters;
	array_template<string_id> m_animated_parameters;
	array_template<s_shader_template_parameter> m_shader_template_parameters;
	array_template<s_shader_pass_parameter> m_shader_pass_parameters;
	array_template<s_shader_pass_parameter> m_bitmap_parameters;
	array_template<s_shader_pass_postprocess_constant_new> m_pixel_constants;
	array_template<s_shader_pass_postprocess_constant_new> m_vertex_constants;
	array_template<s_shader_postprocess_bitmap_parameter> m_bitmaps;

	char const *m_name;
	s_shader_pass_definition *m_source_pass_definition;
	s_shader_pass_implementation const *m_source_implementation;
	long m_implementation_index;
	s_shader_pass_postprocess_definition_new *m_pass_postprocess_definition;
	s_shader_pass_postprocess_implementation_new *m_pass_postprocess_implementation;
	s_shader_template_postprocess_definition_new *m_template_postprocess_definition;
	long m_unknown7c;
	long m_unknown80;
};

#endif // TAG_BUILD

#ifdef TAG_BUILD

/* ---------- prototypes */

void create_tag_reference(tag_reference *reference);

/* ---------- macros */

/* 1 and up for the registers that #def names, 0 for all others */
#define REGISTER_POINTER_INDEX(parse_register) FLOOR((parse_register) - (_parse_register_user_defined0 - 1), 0)

#endif // TAG_BUILD

/* ---------- globals */

/* Every extern a shader pass can name, in the order of its list. */
static s_shader_extern_definition const g_extern_remapping[] =
{
	{ 0, _shader_extern_type_value, NONE, 0, 0, false },
	{ 1, _shader_extern_type_color, 0, 0, _shader_extern_view_flag, true },
	{ 2, _shader_extern_type_color, 1, 0, _shader_extern_view_flag, true },
	{ 3, _shader_extern_type_color, 2, 0, _shader_extern_view_flag, true },
	{ 4, _shader_extern_type_color, 3, 1, _shader_extern_object_flag, false },
	{ 5, _shader_extern_type_color, 4, 1, _shader_extern_object_flag, false },
	{ 6, _shader_extern_type_value, 0, 1, _shader_extern_object_flag, false },
	{ 7, _shader_extern_type_color, 5, 0, _shader_extern_light_flag, false },
	{ 8, _shader_extern_type_color, 6, 0, _shader_extern_light_flag, false },
	{ 9, _shader_extern_type_color, 7, 0, _shader_extern_light_flag, true },
	{ 10, _shader_extern_type_color, 8, 0, _shader_extern_light_flag, true },
	{ 11, _shader_extern_type_color, 9, 0, _shader_extern_light_flag, true },
	{ 12, _shader_extern_type_color, 10, 1, _shader_extern_light_flag, true },
	{ 13, _shader_extern_type_color, 11, 1, _shader_extern_light_flag, true },
	{ 14, _shader_extern_type_color, 12, 1, _shader_extern_light_flag, true },
	{ 15, _shader_extern_type_value, 1, 1, _shader_extern_light_flag, false },
	{ 16, _shader_extern_type_color, 13, 1, _shader_extern_light_flag, false },
	{ 17, _shader_extern_type_value, 2, 1, _shader_extern_object_lighting_flag, false },
	{ 18, _shader_extern_type_color, 14, 1, _shader_extern_object_lighting_flag, true },
	{ 19, _shader_extern_type_color, 15, 1, _shader_extern_object_lighting_flag, false },
	{ 20, _shader_extern_type_color, 16, 1, _shader_extern_object_lighting_flag, true },
	{ 21, _shader_extern_type_color, 17, 1, _shader_extern_object_lighting_flag, false },
	{ 22, _shader_extern_type_color, 18, 0, _shader_extern_view_flag, false },
	{ 23, _shader_extern_type_value, 10, 0, _shader_extern_view_flag, false },
	{ 24, _shader_extern_type_color, 19, 0, _shader_extern_view_flag, false },
	{ 25, _shader_extern_type_value, 3, 0, _shader_extern_view_flag, false },
	{ 26, _shader_extern_type_value, 4, 0, _shader_extern_view_flag, false },
	{ 27, _shader_extern_type_value, 5, 1, _shader_extern_view_flag, false },
	{ 28, _shader_extern_type_value, 6, 1, _shader_extern_view_flag, false },
	{ 29, _shader_extern_type_color, 20, 1, _shader_extern_view_flag, false },
	{ 30, _shader_extern_type_value, 7, 1, _shader_extern_view_flag, false },
	{ 31, _shader_extern_type_value, 8, 1, _shader_extern_object_flag, false },
	{ 32, _shader_extern_type_value, 9, 1, _shader_extern_object_flag, false },
	{ 33, _shader_extern_type_switch, 0, 0, _shader_extern_light_flag, false },
	{ 34, _shader_extern_type_switch, 1, 0, _shader_extern_light_flag, false },
	{ 35, _shader_extern_type_switch, 2, 0, _shader_extern_light_flag, false },
	{ 36, _shader_extern_type_switch, 3, 0, _shader_extern_light_flag, false },
	{ 37, _shader_extern_type_switch, 4, 0, _shader_extern_shader_flag, false },
	{ 38, _shader_extern_type_value, 11, 0, 0, false },
	{ 39, _shader_extern_type_value, 12, 0, 0, false },
	{ 40, _shader_extern_type_value, 13, 0, 0, false },
	{ 41, _shader_extern_type_value, 14, 0, 0, false },
	{ 42, _shader_extern_type_value, 15, 0, 0, false },
	{ 43, _shader_extern_type_value, 16, 1, _shader_extern_object_flag | _shader_extern_light_flag, false },
	{ 44, _shader_extern_type_value, 17, 0, _shader_extern_light_flag, false },
	{ 45, _shader_extern_type_value, 18, 0, _shader_extern_view_flag, false },
	{ 46, _shader_extern_type_value, 19, 0, _shader_extern_view_flag, false },
	{ 47, _shader_extern_type_value, 20, 0, _shader_extern_view_flag, false },
	{ 48, _shader_extern_type_color, 21, 1, _shader_extern_object_flag, false },
	{ 49, _shader_extern_type_color, 22, 1, _shader_extern_object_flag, false },
	{ 50, _shader_extern_type_color, 23, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 51, _shader_extern_type_switch, 5, 0, _shader_extern_shader_flag, false },
	{ 52, _shader_extern_type_color, 24, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 53, _shader_extern_type_value, 21, 0, _shader_extern_shader_flag, false },
	{ 54, _shader_extern_type_value, 22, 0, _shader_extern_object_lighting_flag, false },
	{ 55, _shader_extern_type_value, 23, 1, _shader_extern_object_lighting_flag, false },
	{ 56, _shader_extern_type_value, 24, 0, _shader_extern_view_flag, false },
	{ 57, _shader_extern_type_color, 25, 0, _shader_extern_view_flag, false },
	{ 58, _shader_extern_type_color, 26, 0, _shader_extern_view_flag, false },
	{ 59, _shader_extern_type_value, 25, 0, _shader_extern_view_flag, false },
	{ 60, _shader_extern_type_value, 26, 0, _shader_extern_view_flag, false },
	{ 61, _shader_extern_type_value, 27, 0, _shader_extern_view_flag, false },
	{ 62, _shader_extern_type_value, 28, 0, _shader_extern_view_flag, false },
	{ 63, _shader_extern_type_color, 27, 0, _shader_extern_view_flag, false },
	{ 64, _shader_extern_type_color, 28, 0, _shader_extern_view_flag, false },
	{ 65, _shader_extern_type_value, 29, 0, _shader_extern_view_flag, false },
	{ 66, _shader_extern_type_value, 30, 0, _shader_extern_view_flag, false },
	{ 67, _shader_extern_type_value, 31, 0, _shader_extern_view_flag, false },
	{ 68, _shader_extern_type_value, 32, 0, _shader_extern_view_flag, false },
	{ 69, _shader_extern_type_color, 29, 0, _shader_extern_view_flag, false },
	{ 70, _shader_extern_type_color, 30, 0, _shader_extern_view_flag, false },
	{ 71, _shader_extern_type_value, 33, 0, _shader_extern_view_flag, false },
	{ 72, _shader_extern_type_color, 31, 0, _shader_extern_view_flag, false },
	{ 73, _shader_extern_type_color, 32, 0, _shader_extern_view_flag, false },
	{ 74, _shader_extern_type_value, 34, 0, _shader_extern_view_flag, false },
	{ 75, _shader_extern_type_value, 35, 0, _shader_extern_view_flag, false },
	{ 76, _shader_extern_type_value, 36, 0, _shader_extern_view_flag, false },
	{ 77, _shader_extern_type_color, 33, 1, _shader_extern_light_flag, false },
	{ 78, _shader_extern_type_color, 34, 1, _shader_extern_light_flag, false },
	{ 79, _shader_extern_type_color, 35, 1, _shader_extern_shader_flag | _shader_extern_object_lighting_flag, false },
	{ 80, _shader_extern_type_switch, 6, 0, _shader_extern_light_flag, false },
	{ 81, _shader_extern_type_switch, 7, 0, _shader_extern_light_flag, false },
	{ 82, _shader_extern_type_value, 37, 1, _shader_extern_object_flag, false },
	{ 83, _shader_extern_type_value, 38, 1, _shader_extern_object_flag, false },
	{ 84, _shader_extern_type_color, 36, 1, _shader_extern_light_flag, false },
	{ 85, _shader_extern_type_color, 37, 1, _shader_extern_light_flag, false },
	{ 86, _shader_extern_type_color, 38, 1, _shader_extern_light_flag, false },
	{ 87, _shader_extern_type_color, 39, 1, _shader_extern_light_flag, false },
	{ 88, _shader_extern_type_color, 40, 1, _shader_extern_object_flag, false },
	{ 89, _shader_extern_type_color, 41, 1, _shader_extern_view_flag, true },
	{ 90, _shader_extern_type_value, 39, 1, _shader_extern_view_flag, false },
	{ 91, _shader_extern_type_value, 40, 1, _shader_extern_light_flag, false },
	{ 92, _shader_extern_type_value, 41, 1, _shader_extern_light_flag, false },
	{ 93, _shader_extern_type_value, 42, 1, _shader_extern_light_flag, false },
};

unsigned long k_object_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_light_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_object_lighting_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_view_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_shader_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_vector_colors[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
unsigned long k_object_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_light_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_object_lighting_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_view_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_shader_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
unsigned long k_object_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_light_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_object_lighting_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_view_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
unsigned long k_shader_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];

#ifdef TAG_BUILD

/* The states of the textures that the game supplies, by e_shader_texture_extern. */
static s_shader_texture_extern_definition const k_shader_texture_extern_definitions[k_shader_texture_extern_count] =
{
	{ false, NONE, NONE, NONE, NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_POINT, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ true, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ true, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_BORDER, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, NONE, NONE, NONE, NONE },
	{ false, NONE, NONE, NONE, NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ false, XBOX_D3DTADDRESS_CLAMP, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_NONE },
	{ true, NONE, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR, XBOX_D3DTEXF_LINEAR },
	{ false, NONE, NONE, NONE, NONE }
};

/* the limits of the blocks */
enum
{
	k_number_of_extern_references = 1024,
	k_number_of_render_states = 1024,
	k_number_of_texture_stage_states = 1024,
	k_number_of_render_state_parameters = 1024,
	k_number_of_texture_stage_state_parameters = 1024,
	k_number_of_textures = 1024,
	k_number_of_vertex_shader_constants = 1024,
	k_number_of_pixel_shader_constants = 1024,
	k_number_of_pixel_shader_fragments = 1024,
	k_number_of_pixel_shader_permutations = 1024,
	k_number_of_pixel_shader_combiners = 1024,
	k_number_of_pixel_shader_register_ptrs = 1024,
	k_number_of_shader_pass_implementations = 1024,
	k_number_of_shader_postprocess_bitmaps = 1024,
	k_number_of_shader_postprocess_bitmap_transforms = 1024,
	k_number_of_shader_postprocess_values = 1024,
	k_number_of_shader_postprocess_colors = 1024,
	k_number_of_shader_postprocess_bitmap_transform_overlays = 1024,
	k_number_of_shader_postprocess_value_overlays = 1024,
	k_number_of_shader_postprocess_color_overlays = 1024,
	k_kilo = 1024,
	k_number_of_shader_passes = 1024,
	k_number_of_shader_implementations = 1024,
	k_number_of_shader_levels_of_detail = 1024
};

extern enum_definition global_shader_parameter_type_enum;
extern enum_definition shader_pass_pixel_shader_constant_component_mask_enum;
extern tag_struct_definition color_function_struct;
extern tag_struct_definition scalar_function_struct;

TAG_STRUCT(tag_block_index_struct, 'shtb', "", sizeof(s_tag_block_index))
{
	{ _field_short_integer, "block index data" },
	FIELD_TERMINATOR
};

TAG_BLOCK(extern_reference_block, k_number_of_extern_references, sizeof(s_extern_reference), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "extern index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(render_state_block, k_number_of_render_states, sizeof(s_render_state), NULL, NULL, NULL)
{
	{ _field_char_integer, "state index" },
	{ _field_long_integer, "state value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(texture_stage_state_block, k_number_of_texture_stage_states, sizeof(s_texture_stage_state), NULL, NULL, NULL)
{
	{ _field_char_integer, "state index" },
	{ _field_char_integer, "stage index" },
	{ _field_long_integer, "state value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(render_state_parameter_block, k_number_of_render_state_parameters, sizeof(s_render_state_parameter), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "parameter type" },
	{ _field_char_integer, "state index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(texture_stage_state_parameter_block, k_number_of_texture_stage_state_parameters, sizeof(s_texture_stage_state_parameter), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "parameter type" },
	{ _field_char_integer, "state index" },
	{ _field_char_integer, "stage index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(texture_block, k_number_of_textures, sizeof(s_texture), NULL, NULL, NULL)
{
	{ _field_char_integer, "stage index" },
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "global texture index" },
	{ _field_char_integer, "flags" },
	FIELD_TERMINATOR
};

TAG_BLOCK(vertex_shader_constant_block, k_number_of_vertex_shader_constants, sizeof(s_vertex_shader_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "register index" },
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "destination mask" },
	{ _field_char_integer, "scale by texture stage" },
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_constant_block, k_number_of_pixel_shader_constants, sizeof(s_pixel_shader_constant), NULL, NULL, NULL)
{
	{ _field_char_enum, "parameter type", &global_shader_parameter_type_enum },
	{ _field_char_integer, "combiner index" },
	{ _field_char_integer, "register index" },
	{ _field_char_enum, "component mask", &shader_pass_pixel_shader_constant_component_mask_enum },
	FIELD_PAD(1),
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_fragment_block, k_number_of_pixel_shader_fragments, sizeof(s_pixel_shader_fragment), NULL, NULL, NULL)
{
	{ _field_short_integer, "switch parameter index" },
	{ _field_struct, "permutations index", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(pixel_shader_permutation_flags, 1)
{
	"has final combiner"
};

TAG_BLOCK(pixel_shader_permutation_block, k_number_of_pixel_shader_permutations, sizeof(s_pixel_shader_permutation), NULL, NULL, NULL)
{
	{ _field_short_integer, "enum index" },
	{ _field_word_flags, "flags", &pixel_shader_permutation_flags },
	{ _field_struct, "constants", &tag_block_index_struct },
	{ _field_struct, "combiners", &tag_block_index_struct },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_combiner_block, k_number_of_pixel_shader_combiners, sizeof(s_pixel_shader_combiner), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_argb_color, "constant color0" },
	{ _field_argb_color, "constant color1" },
	{ _field_char_integer, "color A register ptr index" },
	{ _field_char_integer, "color B register ptr index" },
	{ _field_char_integer, "color C register ptr index" },
	{ _field_char_integer, "color D register ptr index" },
	{ _field_char_integer, "alpha A register ptr index" },
	{ _field_char_integer, "alpha B register ptr index" },
	{ _field_char_integer, "alpha C register ptr index" },
	{ _field_char_integer, "alpha D register ptr index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_register_ptr_block, k_number_of_pixel_shader_register_ptrs, sizeof(s_pixel_shader_register_ptr), NULL, NULL, NULL)
{
	{ _field_char_integer, "index" },
	{ _field_char_integer, "register data" },
	FIELD_TERMINATOR
};

TAG_STRUCT(shader_gpu_state_struct, 'GPUS', "", sizeof(s_shader_gpu_state))
{
	{ _field_block, "render states", &render_state_block },
	{ _field_block, "texture stage states", &texture_stage_state_block },
	{ _field_block, "render state parameters", &render_state_parameter_block },
	{ _field_block, "texture stage parameters", &texture_stage_state_parameter_block },
	{ _field_block, "textures", &texture_block },
	{ _field_block, "Vn constants", &vertex_shader_constant_block },
	{ _field_block, "Cn constants", &vertex_shader_constant_block },
	FIELD_TERMINATOR
};

TAG_STRUCT(shader_gpu_state_reference_struct, 'GPUR', "", sizeof(s_shader_gpu_state_reference))
{
	{ _field_struct, "render states", &tag_block_index_struct },
	{ _field_struct, "texture stage states", &tag_block_index_struct },
	{ _field_struct, "render state parameters", &tag_block_index_struct },
	{ _field_struct, "texture stage parameters", &tag_block_index_struct },
	{ _field_struct, "textures", &tag_block_index_struct },
	{ _field_struct, "Vn constants", &tag_block_index_struct },
	{ _field_struct, "Cn constants", &tag_block_index_struct },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(shader_pass_postprocess_vertex_shader_reference, 'vrtx');

TAG_BLOCK(shader_pass_postprocess_implementation_block, k_number_of_shader_pass_implementations, sizeof(s_shader_pass_postprocess_implementation), NULL, NULL, NULL)
{
	{ _field_struct, "GPU state", &shader_gpu_state_struct },
	{ _field_struct, "GPU constant state", &shader_gpu_state_reference_struct },
	{ _field_struct, "GPU volatile state", &shader_gpu_state_reference_struct },
	{ _field_struct, "GPU default state", &shader_gpu_state_reference_struct },
	{ _field_tag_reference, "vertex shader", &shader_pass_postprocess_vertex_shader_reference },
	FIELD_SKIP(8),
	FIELD_SKIP(8),
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_block, "value externs", &extern_reference_block },
	{ _field_block, "color externs", &extern_reference_block },
	{ _field_block, "switch externs", &extern_reference_block },
	{ _field_short_integer, "bitmap parameter count" },
	FIELD_PAD(2),
	FIELD_SKIP(240),
	{ _field_block, "pixel shader fragments", &pixel_shader_fragment_block },
	{ _field_block, "pixel shader permutations", &pixel_shader_permutation_block },
	{ _field_block, "pixel shader combiners", &pixel_shader_combiner_block },
	{ _field_block, "pixel shader constants", &pixel_shader_constant_block },
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	FIELD_TERMINATOR
};

static tag_field_set shader_pass_postprocess_implementation_struct_block_field_sets[1] =
{
	TAG_FIELD_SET_FULL(shader_pass_postprocess_implementation_block_fields, 0, NULL, sizeof(s_shader_pass_postprocess_implementation), sizeof(s_shader_pass_postprocess_implementation), 0, 0)
};

static TAG_BLOCK_DEFINITION(shader_pass_postprocess_implementation_struct_block, "shader_pass_postprocess_implementation_struct", 1, shader_pass_postprocess_implementation_struct_block_field_sets, NULL, NULL, NULL, NULL, NULL);

static tag_struct_definition shader_pass_postprocess_implementation_struct = { "shader_pass_postprocess_implementation_struct", 'PASS', "", &shader_pass_postprocess_implementation_struct_block };

TAG_BLOCK(shader_postprocess_bitmap_block, k_number_of_shader_postprocess_bitmaps, sizeof(s_shader_postprocess_bitmap), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "flags" },
	{ _field_long_integer, "bitmap group index" },
	{ _field_real, "log bitmap dimension" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_bitmap_transform_block, k_number_of_shader_postprocess_bitmap_transforms, sizeof(s_shader_postprocess_bitmap_transform), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "bitmap transform index" },
	{ _field_real, "value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_value_block, k_number_of_shader_postprocess_values, sizeof(s_shader_postprocess_value), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_real, "value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_color_block, k_number_of_shader_postprocess_colors, sizeof(s_shader_postprocess_color), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_real_rgb_color, "color" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_bitmap_transform_overlay_block, k_number_of_shader_postprocess_bitmap_transform_overlays, sizeof(s_shader_postprocess_bitmap_transform_overlay), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_char_integer, "transform index" },
	{ _field_char_integer, "animation property type" },
	{ _field_string_id, "input name" },
	{ _field_string_id, "range name" },
	{ _field_real, "time period in seconds" },
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_value_overlay_block, k_number_of_shader_postprocess_value_overlays, sizeof(s_shader_postprocess_value_overlay), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_string_id, "input name" },
	{ _field_string_id, "range name" },
	{ _field_real, "time period in seconds" },
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_color_overlay_block, k_number_of_shader_postprocess_color_overlays, sizeof(s_shader_postprocess_color_overlay), NULL, NULL, NULL)
{
	{ _field_char_integer, "parameter index" },
	{ _field_string_id, "input name" },
	{ _field_string_id, "range name" },
	{ _field_real, "time period in seconds" },
	{ _field_struct, "function", &color_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_vertex_shader_constant_block, k_kilo, sizeof(s_shader_vertex_shader_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "register index" },
	{ _field_char_integer, "register bank" },
	{ _field_real, "data" },
	{ _field_real, "data" },
	{ _field_real, "data" },
	{ _field_real, "data" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_layer_block, k_number_of_render_layers, sizeof(s_shader_postprocess_layer), NULL, NULL, NULL)
{
	{ _field_struct, "passes", &tag_block_index_struct },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(shader_postprocess_pass_reference, 'spas');

TAG_BLOCK(shader_postprocess_pass_block, k_number_of_shader_passes, sizeof(s_shader_postprocess_pass), NULL, NULL, NULL)
{
	{ _field_tag_reference, "shader pass", &shader_postprocess_pass_reference },
	{ _field_struct, "implementations", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_implementation_block, k_number_of_shader_implementations, sizeof(s_shader_postprocess_implementation), NULL, NULL, NULL)
{
	{ _field_struct, "GPU constant state", &shader_gpu_state_reference_struct },
	{ _field_struct, "GPU volatile state", &shader_gpu_state_reference_struct },
	{ _field_struct, "bitmap parameters", &tag_block_index_struct },
	{ _field_struct, "bitmap transforms", &tag_block_index_struct },
	{ _field_struct, "value parameters", &tag_block_index_struct },
	{ _field_struct, "color parameters", &tag_block_index_struct },
	{ _field_struct, "bitmap transform overlays", &tag_block_index_struct },
	{ _field_struct, "value overlays", &tag_block_index_struct },
	{ _field_struct, "color overlays", &tag_block_index_struct },
	{ _field_struct, "vertex shader constants", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_level_of_detail_block, k_number_of_shader_levels_of_detail, sizeof(s_shader_postprocess_level_of_detail), NULL, NULL, NULL)
{
	{ _field_real, "projected height percentage" },
	{ _field_long_integer, "available layers" },
	{ _field_block, "layers", &shader_postprocess_layer_block },
	{ _field_block, "passes", &shader_postprocess_pass_block },
	{ _field_block, "implementations", &shader_postprocess_implementation_block },
	{ _field_block, "bitmaps", &shader_postprocess_bitmap_block },
	{ _field_block, "bitmap transforms", &shader_postprocess_bitmap_transform_block },
	{ _field_block, "values", &shader_postprocess_value_block },
	{ _field_block, "colors", &shader_postprocess_color_block },
	{ _field_block, "bitmap transform overlays", &shader_postprocess_bitmap_transform_overlay_block },
	{ _field_block, "value overlays", &shader_postprocess_value_overlay_block },
	{ _field_block, "color overlays", &shader_postprocess_color_overlay_block },
	{ _field_block, "vertex shader constants", &shader_postprocess_vertex_shader_constant_block },
	{ _field_struct, "GPU state", &shader_gpu_state_struct },
	FIELD_TERMINATOR
};

static tag_field_set shader_postprocess_level_of_detail_struct_block_field_sets[1] =
{
	TAG_FIELD_SET_FULL(shader_postprocess_level_of_detail_block_fields, 0, NULL, sizeof(s_shader_postprocess_level_of_detail), sizeof(s_shader_postprocess_level_of_detail), 0, 0)
};

static TAG_BLOCK_DEFINITION(shader_postprocess_level_of_detail_struct_block, "shader_postprocess_level_of_detail_struct", 1, shader_postprocess_level_of_detail_struct_block_field_sets, NULL, NULL, NULL, NULL, NULL);

static tag_struct_definition shader_postprocess_level_of_detail_struct = { "shader_postprocess_level_of_detail_struct", 'SHAD', "", &shader_postprocess_level_of_detail_struct_block };

/* the names of the directives, by e_pixel_shader_code_line */
static char const *g_pixel_shader_code_line_names[k_pixel_shader_code_line_count] =
{
	"switch",
	"case",
	"endswitch",
	"def",
	"set",
	"force-fragmented",
	"",
	"",
	"end"
};

/* The render states that are not written into each pass. */
static s_render_state g_default_render_states[] =
{
	{ XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE },
	{ XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW },
	{ XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL },
	{ XBOX_D3DRS_ZBIAS, 0 },
	{ XBOX_D3DRS_ALPHATESTENABLE, false },
	{ XBOX_D3DRS_SAMPLEALPHA, 0 },
	{ XBOX_D3DRS_ALPHAREF, 0 },
	{ XBOX_D3DRS_CULLMODE, XBOX_D3DCULL_CW },
	{ XBOX_D3DRS_FRONTFACE, XBOX_D3DFRONT_CW }
};

TAG_BLOCK(tag_block_index_block, k_kilo, sizeof(s_tag_block_index), NULL, NULL, NULL)
{
	{ _field_struct, "indices", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_level_of_detail_new_block, k_kilo, sizeof(s_shader_postprocess_level_of_detail_new), NULL, NULL, NULL)
{
	{ _field_long_integer, "available layer flags" },
	{ _field_struct, "layers", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_bitmap_new_block, k_kilo, sizeof(s_shader_postprocess_bitmap_new), NULL, NULL, NULL)
{
	{ _field_long_integer, "bitmap group" },
	{ _field_long_integer, "bitmap index" },
	{ _field_real, "log bitmap dimension" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_implementation_new_block, k_kilo, sizeof(s_shader_postprocess_implementation_new), NULL, NULL, NULL)
{
	{ _field_struct, "bitmap transforms", &tag_block_index_struct },
	{ _field_struct, "render states", &tag_block_index_struct },
	{ _field_struct, "texture states", &tag_block_index_struct },
	{ _field_struct, "pixel constants", &tag_block_index_struct },
	{ _field_struct, "vertex constants", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_overlay_new_block, k_kilo, sizeof(s_shader_postprocess_overlay_new), NULL, NULL, NULL)
{
	{ _field_string_id, "input name" },
	{ _field_string_id, "range name" },
	{ _field_real, "time period in seconds" },
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_overlay_reference_new_block, k_kilo, sizeof(s_shader_postprocess_overlay_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "overlay index" },
	{ _field_short_integer, "transform index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_animated_parameter_new_block, k_kilo, sizeof(s_shader_postprocess_animated_parameter), NULL, NULL, NULL)
{
	{ _field_struct, "overlay references", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_animated_parameter_reference_new_block, k_kilo, sizeof(s_shader_postprocess_animated_parameter_reference), NULL, NULL, NULL)
{
	FIELD_SKIP(3),
	{ _field_char_integer, "parameter index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_bitmap_property_block, k_shader_bitmap_property_count, sizeof(s_shader_postprocess_bitmap_property), NULL, NULL, NULL)
{
	{ _field_short_integer, "bitmap index" },
	{ _field_short_integer, "animated parameter index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_color_property_block, k_shader_color_property_count, sizeof(s_shader_postprocess_color_property), NULL, NULL, NULL)
{
	{ _field_real_rgb_color, "color" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_value_property_block, k_shader_value_property_count, sizeof(s_shader_postprocess_value_property), NULL, NULL, NULL)
{
	{ _field_real, "value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_template_postprocess_level_of_detail_new_block, k_kilo, sizeof(s_shader_template_postprocess_level_of_detail_new), NULL, NULL, NULL)
{
	{ _field_struct, "layers", &tag_block_index_struct },
	{ _field_long_integer, "available layers" },
	{ _field_real, "projected height percentage" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_template_postprocess_pass_new_block, k_kilo, sizeof(s_shader_template_postprocess_pass_new), NULL, NULL, NULL)
{
	{ _field_tag_reference, "pass", &shader_postprocess_pass_reference },
	{ _field_struct, "implementations", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_template_postprocess_implementation_new_block, k_kilo, sizeof(s_shader_template_postprocess_implementation_new), NULL, NULL, NULL)
{
	{ _field_struct, "bitmaps", &tag_block_index_struct },
	{ _field_struct, "pixel constants", &tag_block_index_struct },
	{ _field_struct, "vertex constants", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_template_postprocess_remapping_new_block, k_kilo, sizeof(s_shader_template_postprocess_remapping_new), NULL, NULL, NULL)
{
	FIELD_SKIP(3),
	{ _field_char_integer, "source index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_implementation_new_block, k_kilo, sizeof(s_shader_pass_postprocess_implementation_new), NULL, NULL, NULL)
{
	{ _field_struct, "textures", &tag_block_index_struct },
	{ _field_struct, "render states", &tag_block_index_struct },
	{ _field_struct, "texture states", &tag_block_index_struct },
	FIELD_SKIP(240),
	{ _field_struct, "ps fragments", &tag_block_index_struct },
	{ _field_struct, "ps permutations", &tag_block_index_struct },
	{ _field_struct, "ps combiners", &tag_block_index_struct },
	{ _field_tag_reference, "vertex shader", &shader_pass_postprocess_vertex_shader_reference },
	FIELD_SKIP(8),
	FIELD_SKIP(8),
	FIELD_SKIP(4),
	FIELD_SKIP(4),
	{ _field_struct, "default render states", &tag_block_index_struct },
	{ _field_struct, "render state externs", &tag_block_index_struct },
	{ _field_struct, "texture state externs", &tag_block_index_struct },
	{ _field_struct, "pixel constant externs", &tag_block_index_struct },
	{ _field_struct, "vertex constant externs", &tag_block_index_struct },
	{ _field_struct, "ps constants", &tag_block_index_struct },
	{ _field_struct, "vs constants", &tag_block_index_struct },
	{ _field_struct, "pixel constant info", &tag_block_index_struct },
	{ _field_struct, "vertex constant info", &tag_block_index_struct },
	{ _field_struct, "render state info", &tag_block_index_struct },
	{ _field_struct, "texture state info", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_texture_new_block, k_kilo, sizeof(s_shader_pass_postprocess_texture_new), NULL, NULL, NULL)
{
	{ _field_char_integer, "bitmap parameter index" },
	{ _field_char_integer, "bitmap extern index" },
	{ _field_char_integer, "texture stage index" },
	{ _field_char_integer, "flags" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_texture_state_block, k_kilo, sizeof(s_shader_pass_postprocess_texture_state), NULL, NULL, NULL)
{
	FIELD_SKIP(24),
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_permutation_new_block, k_kilo, sizeof(s_pixel_shader_permutation_new), NULL, NULL, NULL)
{
	{ _field_short_integer, "enum index" },
	{ _field_short_integer, "flags" },
	{ _field_struct, "combiners", &tag_block_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_extern_new_block, k_kilo, sizeof(s_shader_pass_postprocess_extern_new), NULL, NULL, NULL)
{
	FIELD_SKIP(3),
	{ _field_char_integer, "extern index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_constant_new_block, k_kilo, sizeof(s_shader_pass_postprocess_constant_new), NULL, NULL, NULL)
{
	{ _field_string_id, "parameter name" },
	{ _field_char_integer, "component mask" },
	{ _field_char_integer, "scale by texture stage" },
	{ _field_char_integer, "function index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_constant_info_new_block, k_kilo, sizeof(s_shader_pass_postprocess_constant_info_new), NULL, NULL, NULL)
{
	{ _field_string_id, "parameter name" },
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel32_block, k_kilo, sizeof(pixel32), NULL, NULL, NULL)
{
	{ _field_argb_color, "color" },
	FIELD_TERMINATOR
};

TAG_BLOCK(real_vector4d_block, k_kilo, sizeof(real_vector4d), NULL, NULL, NULL)
{
	{ _field_real_vector3d, "vector3" },
	{ _field_real, "w" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(shader_postprocess_definition_new_block, 1, sizeof(s_shader_postprocess_definition_new), NULL, NULL, NULL)
{
	{ _field_long_integer, "shader template index" },
	{ _field_block, "bitmaps", &shader_postprocess_bitmap_new_block },
	{ _field_block, "pixel constants", &pixel32_block },
	{ _field_block, "vertex constants", &real_vector4d_block },
	{ _field_block, "levels of detail", &shader_postprocess_level_of_detail_new_block },
	{ _field_block, "layers", &tag_block_index_block },
	{ _field_block, "passes", &tag_block_index_block },
	{ _field_block, "implementations", &shader_postprocess_implementation_new_block },
	{ _field_block, "overlays", &shader_postprocess_overlay_new_block },
	{ _field_block, "overlay references", &shader_postprocess_overlay_reference_new_block },
	{ _field_block, "animated parameters", &shader_postprocess_animated_parameter_new_block },
	{ _field_block, "animated parameter references", &shader_postprocess_animated_parameter_reference_new_block },
	{ _field_block, "bitmap properties", &shader_postprocess_bitmap_property_block },
	{ _field_block, "color properties", &shader_postprocess_color_property_block },
	{ _field_block, "value properties", &shader_postprocess_value_property_block },
	{ _field_block, "old levels of detail", &shader_postprocess_level_of_detail_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(shader_template_postprocess_definition_new_block, 1, sizeof(s_shader_template_postprocess_definition_new), NULL, NULL, NULL)
{
	{ _field_block, "levels of detail", &shader_template_postprocess_level_of_detail_new_block },
	{ _field_block, "layers", &tag_block_index_block },
	{ _field_block, "passes", &shader_template_postprocess_pass_new_block },
	{ _field_block, "implementations", &shader_template_postprocess_implementation_new_block },
	{ _field_block, "remappings", &shader_template_postprocess_remapping_new_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(shader_pass_postprocess_definition_new_block, 1, sizeof(s_shader_pass_postprocess_definition_new), NULL, NULL, NULL)
{
	{ _field_block, "implementations", &shader_pass_postprocess_implementation_new_block },
	{ _field_block, "textures", &shader_pass_postprocess_texture_new_block },
	{ _field_block, "render states", &render_state_block },
	{ _field_block, "texture states", &shader_pass_postprocess_texture_state_block },
	{ _field_block, "ps fragments", &pixel_shader_fragment_block },
	{ _field_block, "ps permutations", &pixel_shader_permutation_new_block },
	{ _field_block, "ps combiners", &pixel_shader_combiner_block },
	{ _field_block, "externs", &shader_pass_postprocess_extern_new_block },
	{ _field_block, "constants", &shader_pass_postprocess_constant_new_block },
	{ _field_block, "constant info", &shader_pass_postprocess_constant_info_new_block },
	{ _field_block, "old implementations", &shader_pass_postprocess_implementation_block },
	FIELD_TERMINATOR
};

/* ---------- private inline code */

/* the elements that are added to a block from now on */
void tag_block_index_new(s_tag_block_index &block_index, tag_block const &block)
{
	match_assert(THIS_FILE, 2344, block.count<(1<<k_tag_block_index_start_bits)-1);

	block_index.count = 0;
	block_index.start_index = block.count;
}

template<typename t_type>
t_type *tag_block_add(tag_block *block)
{
	t_type *element = NULL;
	long element_index = tag_block_add_element(block);

	if (element_index != NONE)
	{
		element = TAG_BLOCK_GET_ELEMENT(block, element_index, t_type);
	}

	return element;
}

template<typename t_type>
t_type *tag_block_index_add_element(tag_block *block, s_tag_block_index &block_index_ref)
{
	t_type *element = NULL;
	long element_index = tag_block_add_element(block);

	if (element_index != NONE)
	{
		element = TAG_BLOCK_GET_ELEMENT(block, element_index, t_type);

		match_assert(THIS_FILE, 324, block_index_ref.count<(1<<k_tag_block_index_count_bits)-1);

		block_index_ref.count++;
	}

	return element;
}

inline long least_significant_bit(unsigned long value)
{
	long bit_index;

	__asm
	{
		bsf ecx, value
		mov bit_index, ecx
	}

	return bit_index;
}

static s_render_state const *get_default_render_state(long state_index)
{
	for (long index = 0; index < NUMBEROF(g_default_render_states); index++)
	{
		if (g_default_render_states[index].state_index == state_index)
		{
			return &g_default_render_states[index];
		}
	}

	return NULL;
}

static long get_parameter_type_from_component_mask(long component_mask)
{
	switch (component_mask)
	{
	case _shader_component_mask_x_value:
	case _shader_component_mask_y_value:
	case _shader_component_mask_z_value:
	case _shader_component_mask_w_value:
		return _shader_parameter_type_value;
	case _shader_component_mask_xyz_rgb_color:
		return _shader_parameter_type_color;
	}

	return _shader_parameter_type_bitmap;
}

#endif // TAG_BUILD

/* ---------- public code */

void shader_initialize_for_game(void)
{
	unsigned long *bitset_lookup[k_shader_extern_type_count][k_shader_extern_dependency_count] =
	{
		{ NULL, NULL, NULL, NULL, NULL },
		{ k_shader_value_externs, k_object_value_externs, k_light_value_externs, k_object_lighting_value_externs, k_view_value_externs },
		{ k_shader_color_externs, k_object_color_externs, k_light_color_externs, k_object_lighting_color_externs, k_view_color_externs },
		{ k_shader_switch_externs, k_object_switch_externs, k_light_switch_externs, k_object_lighting_switch_externs, k_view_switch_externs }
	};

	csmemset(k_object_color_externs, 0, sizeof(k_object_color_externs));
	csmemset(k_light_color_externs, 0, sizeof(k_light_color_externs));
	csmemset(k_object_lighting_color_externs, 0, sizeof(k_object_lighting_color_externs));
	csmemset(k_view_color_externs, 0, sizeof(k_view_color_externs));
	csmemset(k_shader_color_externs, 0, sizeof(k_shader_color_externs));
	csmemset(k_vector_colors, 0, sizeof(k_vector_colors));
	csmemset(k_object_value_externs, 0, sizeof(k_object_value_externs));
	csmemset(k_light_value_externs, 0, sizeof(k_light_value_externs));
	csmemset(k_object_lighting_value_externs, 0, sizeof(k_object_lighting_value_externs));
	csmemset(k_view_value_externs, 0, sizeof(k_view_value_externs));
	csmemset(k_shader_value_externs, 0, sizeof(k_shader_value_externs));
	csmemset(k_object_switch_externs, 0, sizeof(k_object_switch_externs));
	csmemset(k_light_switch_externs, 0, sizeof(k_light_switch_externs));
	csmemset(k_object_lighting_switch_externs, 0, sizeof(k_object_lighting_switch_externs));
	csmemset(k_view_switch_externs, 0, sizeof(k_view_switch_externs));
	csmemset(k_shader_switch_externs, 0, sizeof(k_shader_switch_externs));

	for (long extern_index = 0; extern_index < NUMBEROF(g_extern_remapping); extern_index++)
	{
		s_shader_extern_definition const *remapping = &g_extern_remapping[extern_index];

		for (long extern_dependancy_index = 0; extern_dependancy_index < k_shader_extern_dependency_count; extern_dependancy_index++)
		{
			if (TEST_FLAG(remapping->dependency_flags, extern_dependancy_index))
			{
				BIT_VECTOR_SET_FLAG(bitset_lookup[remapping->parameter_type][extern_dependancy_index], remapping->remapped_extern_index, true);
			}
		}

		if (remapping->vector && remapping->parameter_type == _shader_extern_type_color)
		{
			BIT_VECTOR_SET_FLAG(k_vector_colors, remapping->remapped_extern_index, true);
		}
	}
}

s_shader_postprocess_definition_new const *shader_postprocess_definition_get(long definition_index)
{
	s_shader_postprocess_definition_new const *postprocess = NULL;

	switch (tag_get_group_tag(definition_index))
	{
	case SHADER_DEFINITION_TAG:
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, definition_index);

		postprocess = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
		break;
	}
	case PARTICLE_DEFINITION_TAG:
	case PARTICLE_MODEL_DEFINITION_TAG:
	{
		c_particle_definition_interface const *particle_def = c_particle_definition_interface::get(definition_index);

		postprocess = particle_def->get_postprocess_definition();
		break;
	}
	default:
		match_unreachable(THIS_FILE, 297);
	}

	return postprocess;
}

#ifdef TAG_BUILD

/* ---------- c_shader_postprocess_builder */

c_shader_postprocess_builder::c_shader_postprocess_builder(void)
{
	m_source_implementation = NULL;
	m_pass_postprocess_implementation = NULL;
	m_level_of_detail = NULL;
	m_shader_implementation = NULL;
	m_gpu_state = NULL;
	m_gpu_state_reference = NULL;
	m_name = NULL;
}

c_shader_postprocess_builder::~c_shader_postprocess_builder(void)
{
}

bool c_shader_postprocess_builder::build_shader(s_shader_postprocess_level_of_detail *level_of_detail, s_shader_postprocess_implementation *implementation, char const *name)
{
	bool success;

	m_from_shader = true;

	if (level_of_detail && implementation)
	{
		m_name = name;

		success = build_gpu_state(&level_of_detail->gpu_state, &implementation->gpu_constant_state, false, true) &&
			build_gpu_state(&level_of_detail->gpu_state, &implementation->gpu_volatile_state, true, true) &&
			build_implementation(level_of_detail, implementation, &level_of_detail->gpu_state, &implementation->gpu_constant_state, &implementation->gpu_volatile_state);
		m_name = NULL;
	}
	else
	{
		success = false;
	}

	return success;
}

bool c_shader_postprocess_builder::build_pass(s_shader_pass_postprocess_implementation *pass_implementation, char const *name)
{
	bool success;

	if (pass_implementation)
	{
		m_name = name;
		pass_implementation->bitmap_parameter_count = (short)m_bitmap_parameters.size();
		m_pass_postprocess_implementation = pass_implementation;
		csmemset(pass_implementation->required_texture_externs, 0, sizeof(pass_implementation->required_texture_externs));

		success = build_gpu_state(&pass_implementation->gpu_state, &pass_implementation->gpu_constant_state, false, false) &&
			build_gpu_state(&pass_implementation->gpu_state, &pass_implementation->gpu_volatile_state, true, false) &&
			build_default_render_states(&pass_implementation->gpu_state, &pass_implementation->gpu_constant_state, &pass_implementation->gpu_volatile_state, &pass_implementation->gpu_default_state) &&
			build_pass_implementation(pass_implementation);
		m_name = NULL;
	}
	else
	{
		success = false;
	}

	return success;
}

void c_shader_postprocess_builder::clear(void)
{
	m_shader_parameters.clear();
	m_shader_template_parameters.clear();
	m_value_parameters.clear();
	m_color_parameters.clear();
	m_bitmap_parameters.clear();
	m_switch_parameters.clear();
}

void c_shader_postprocess_builder::initialize(tag_block const *pass_parameters, s_shader_pass_implementation const *source_implementation, tag_block const *shader_parameters, tag_block const *template_categories)
{
	clear();
	m_source_implementation = source_implementation;
	add_pass_parameters(pass_parameters);
	add_shader_parameters(shader_parameters);
	add_template_parameters(template_categories);
}

bool c_shader_postprocess_builder::build_gpu_state(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *gpu_state_reference, bool dynamic, bool from_shader)
{
	bool success;

	match_assert(THIS_FILE, 1400, gpu_state!=NULL);
	match_assert(THIS_FILE, 1401, gpu_state_reference!=NULL);

	m_gpu_state = gpu_state;
	m_gpu_state_reference = gpu_state_reference;
	m_dynamic = dynamic;
	m_from_shader = from_shader;

	match_assert(THIS_FILE, 1410, m_gpu_state->render_states.count<(1<<k_tag_block_index_start_bits)-1);
	match_assert(THIS_FILE, 1411, m_gpu_state->render_state_parameters.count<(1<<k_tag_block_index_start_bits)-1);
	match_assert(THIS_FILE, 1412, m_gpu_state->texture_stage_states.count<(1<<k_tag_block_index_start_bits)-1);
	match_assert(THIS_FILE, 1413, m_gpu_state->textures.count<(1<<k_tag_block_index_start_bits)-1);
	match_assert(THIS_FILE, 1414, m_gpu_state->vn_constants.count<(1<<k_tag_block_index_start_bits)-1);
	match_assert(THIS_FILE, 1415, m_gpu_state->cn_constants.count<(1<<k_tag_block_index_start_bits)-1);

	m_gpu_state_reference->render_states.start_index = m_gpu_state->render_states.count;
	m_gpu_state_reference->render_states.count = 0;
	m_gpu_state_reference->render_state_parameters.start_index = m_gpu_state->render_state_parameters.count;
	m_gpu_state_reference->render_state_parameters.count = 0;
	m_gpu_state_reference->texture_stage_states.start_index = m_gpu_state->texture_stage_states.count;
	m_gpu_state_reference->texture_stage_states.count = 0;
	m_gpu_state_reference->texture_stage_state_parameters.start_index = m_gpu_state->texture_stage_state_parameters.count;
	m_gpu_state_reference->texture_stage_state_parameters.count = 0;
	m_gpu_state_reference->textures.start_index = m_gpu_state->textures.count;
	m_gpu_state_reference->textures.count = 0;
	m_gpu_state_reference->vn_constants.start_index = m_gpu_state->vn_constants.count;
	m_gpu_state_reference->vn_constants.count = 0;
	m_gpu_state_reference->cn_constants.start_index = m_gpu_state->cn_constants.count;
	m_gpu_state_reference->cn_constants.count = 0;

	success = build_render_states();
	success &= build_texture_stage_states();
	success &= build_textures();
	success &= build_vertex_shader_constants();

	m_gpu_state = NULL;
	m_gpu_state_reference = NULL;

	return success;
}

bool c_shader_postprocess_builder::build_implementation(s_shader_postprocess_level_of_detail *level_of_detail, s_shader_postprocess_implementation *implementation, s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state)
{
	bool success;

	match_assert(THIS_FILE, 1454, level_of_detail!=NULL);
	match_assert(THIS_FILE, 1455, implementation!=NULL);

	m_level_of_detail = level_of_detail;
	m_shader_implementation = implementation;

	success = build_shader_parameters(gpu_state, constant_state, dynamic_state);

	m_level_of_detail = NULL;
	m_shader_implementation = NULL;

	return success;
}

bool c_shader_postprocess_builder::build_pass_implementation(s_shader_pass_postprocess_implementation *pass_implementation)
{
	bool success;

	match_assert(THIS_FILE, 1475, pass_implementation!=NULL);

	m_pass_postprocess_implementation = pass_implementation;

	success = build_externs() && build_pixel_shader();

	tag_reference_set(&m_pass_postprocess_implementation->vertex_shader, VERTEX_SHADER_DEFINITION_TAG, m_source_implementation->vertex_shader.name);
	resolve_tag_reference(&m_pass_postprocess_implementation->vertex_shader);

	m_pass_postprocess_implementation = NULL;

	return success;
}

void c_shader_postprocess_builder::add_pass_parameters(tag_block const *pass_parameters)
{
	match_assert(THIS_FILE, 1496, m_bitmap_parameters.size()==0);
	match_assert(THIS_FILE, 1497, m_value_parameters.size()==0);
	match_assert(THIS_FILE, 1498, m_color_parameters.size()==0);
	match_assert(THIS_FILE, 1499, m_switch_parameters.size()==0);

	if (pass_parameters && pass_parameters->count > 0)
	{
		for (long parameter_index = 0; parameter_index < pass_parameters->count; parameter_index++)
		{
			s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(pass_parameters, parameter_index, s_shader_pass_parameter);

			if (parameter->source_extern == 0 || get_extern_type(parameter->source_extern) == parameter->type)
			{
				switch (parameter->type)
				{
				case _shader_parameter_type_bitmap:
					m_bitmap_parameters.add_element(parameter);
					break;
				case _shader_parameter_type_value:
					m_value_parameters.add_element(parameter);
					break;
				case _shader_parameter_type_color:
					m_color_parameters.add_element(parameter);
					break;
				case _shader_parameter_type_switch:
					m_switch_parameters.add_element(parameter);
					break;
				default:
					match_unreachable(THIS_FILE, 1531);
				}
			}
			else
			{
				error(_error_category_shaders, _error_silent, "Invalid extern compiling shader '%s'", m_name);
			}
		}
	}
}

void c_shader_postprocess_builder::add_shader_parameters(tag_block const *shader_parameters)
{
	match_assert(THIS_FILE, 1545, m_shader_parameters.size()==0);

	if (shader_parameters)
	{
		for (long parameter_index = 0; parameter_index < shader_parameters->count; parameter_index++)
		{
			m_shader_parameters.add_element(TAG_BLOCK_GET_ELEMENT(shader_parameters, parameter_index, s_shader_parameter));
		}
	}
}

void c_shader_postprocess_builder::add_template_parameters(tag_block const *template_categories)
{
	match_assert(THIS_FILE, 1560, m_shader_template_parameters.size()==0);

	if (template_categories)
	{
		for (long category_index = 0; category_index < template_categories->count; category_index++)
		{
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(template_categories, category_index, s_shader_template_category);

			for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
			{
				m_shader_template_parameters.add_element(TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter));
			}
		}
	}
}

bool c_shader_postprocess_builder::build_render_states(void)
{
	static unsigned long front_faces[k_shader_state_front_face_count] =
	{
		XBOX_D3DFRONT_CW,
		XBOX_D3DFRONT_CCW
	};
	static unsigned long cull_modes[k_shader_state_cull_mode_count] =
	{
		XBOX_D3DCULL_NONE,
		XBOX_D3DCULL_CW,
		XBOX_D3DCULL_CCW
	};
	static unsigned long compare_functions[k_shader_state_compare_function_count] =
	{
		XBOX_D3DCMP_NEVER,
		XBOX_D3DCMP_LESS,
		XBOX_D3DCMP_EQUAL,
		XBOX_D3DCMP_LESSEQUAL,
		XBOX_D3DCMP_GREATER,
		XBOX_D3DCMP_NOTEQUAL,
		XBOX_D3DCMP_GREATEREQUAL,
		XBOX_D3DCMP_ALWAYS
	};
	static unsigned long blend_functions[k_shader_state_blend_function_count] =
	{
		XBOX_D3DBLENDOP_ADD,
		XBOX_D3DBLENDOP_SUBTRACT,
		XBOX_D3DBLENDOP_REVSUBTRACT,
		XBOX_D3DBLENDOP_MIN,
		XBOX_D3DBLENDOP_MAX,
		XBOX_D3DBLENDOP_ADDSIGNED,
		XBOX_D3DBLENDOP_REVSUBTRACTSIGNED,
		NONE
	};
	static unsigned long blend_factors[k_shader_state_blend_factor_count] =
	{
		XBOX_D3DBLEND_ZERO,
		XBOX_D3DBLEND_ONE,
		XBOX_D3DBLEND_SRCCOLOR,
		XBOX_D3DBLEND_INVSRCCOLOR,
		XBOX_D3DBLEND_SRCALPHA,
		XBOX_D3DBLEND_INVSRCALPHA,
		XBOX_D3DBLEND_DESTCOLOR,
		XBOX_D3DBLEND_INVDESTCOLOR,
		XBOX_D3DBLEND_DESTALPHA,
		XBOX_D3DBLEND_INVDESTALPHA,
		XBOX_D3DBLEND_SRCALPHASAT,
		XBOX_D3DBLEND_CONSTANTCOLOR,
		XBOX_D3DBLEND_INVCONSTANTCOLOR,
		XBOX_D3DBLEND_CONSTANTALPHA,
		XBOX_D3DBLEND_INVCONSTANTALPHA
	};
	static unsigned long color_write_enable[k_shader_state_channels_count] =
	{
		XBOX_D3DCOLORWRITEENABLE_ALL,
		XBOX_D3DCOLORWRITEENABLE_COLOR,
		XBOX_D3DCOLORWRITEENABLE_ALPHA,
		0
	};
	s_shader_state const *state = &m_source_implementation->state;

	if (!m_from_shader && !m_dynamic)
	{
		if (state->channels != _shader_state_channels_custom)
		{
			match_assert(THIS_FILE, 1607, state->channels>=0 && state->channels<NUMBEROF(color_write_enable));

			add_render_state(XBOX_D3DRS_COLORWRITEENABLE, color_write_enable[state->channels]);
		}
		else if (state->channels_state.count > 0)
		{
			s_shader_state_channels_state const *channels_state = TAG_BLOCK_GET_ELEMENT(&state->channels_state, 0, s_shader_state_channels_state);
			unsigned long channels = 0;

			if (TEST_FLAG(channels_state->flags, _shader_state_channel_red_bit))
			{
				channels |= XBOX_D3DCOLORWRITEENABLE_RED;
			}

			if (TEST_FLAG(channels_state->flags, _shader_state_channel_green_bit))
			{
				channels |= XBOX_D3DCOLORWRITEENABLE_GREEN;
			}

			if (TEST_FLAG(channels_state->flags, _shader_state_channel_blue_bit))
			{
				channels |= XBOX_D3DCOLORWRITEENABLE_BLUE;
			}

			if (TEST_FLAG(channels_state->flags, _shader_state_channel_alpha_bit))
			{
				channels |= XBOX_D3DCOLORWRITEENABLE_ALPHA;
			}

			add_render_state(XBOX_D3DRS_COLORWRITEENABLE, channels);
		}
		else
		{
			add_render_state(XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_ALL);
		}

		if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_custom)
		{
			unsigned long source_blend_factors[k_shader_state_alpha_blend_mode_count] =
			{
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_DESTCOLOR,
				XBOX_D3DBLEND_DESTALPHA,
				XBOX_D3DBLEND_SRCALPHA,
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_SRCALPHA,
				XBOX_D3DBLEND_ONE
			};
			unsigned long destination_blend_factors[k_shader_state_alpha_blend_mode_count] =
			{
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_ZERO,
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_ONE,
				XBOX_D3DBLEND_INVSRCALPHA,
				XBOX_D3DBLEND_INVSRCALPHA,
				XBOX_D3DBLEND_ONE
			};

			add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);

			if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_disabled)
			{
				add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, true);
				add_render_state(XBOX_D3DRS_SRCBLEND, source_blend_factors[state->alpha_blend_mode]);
				add_render_state(XBOX_D3DRS_DESTBLEND, destination_blend_factors[state->alpha_blend_mode]);
				add_render_state(XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
			}
			else
			{
				add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
			}
		}
		else
		{
			if (state->alpha_blend_state.count > 0)
			{
				s_shader_state_alpha_blend_state const *alpha_blend_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_blend_state, 0, s_shader_state_alpha_blend_state);

				if (alpha_blend_state->blend_function != _shader_state_blend_function_logic_op)
				{
					add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
					add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, true);
					add_render_state(XBOX_D3DRS_SRCBLEND, blend_factors[alpha_blend_state->source_blend_factor]);
					add_render_state(XBOX_D3DRS_DESTBLEND, blend_factors[alpha_blend_state->destination_blend_factor]);
					add_render_state(XBOX_D3DRS_BLENDOP, blend_functions[alpha_blend_state->blend_function]);
					add_render_state(XBOX_D3DRS_BLENDCOLOR, alpha_blend_state->blend_color);
				}
				else
				{
					add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
					add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_CLEAR | alpha_blend_state->logic_op_flags);
				}
			}
			else
			{
				add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
				add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
			}
		}

		if (state->depth_mode != _shader_state_depth_mode_custom)
		{
			switch (state->depth_mode)
			{
			case _shader_state_depth_mode_disabled:
				add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_FALSE);
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
				break;
			case _shader_state_depth_mode_default_opaque:
				add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
				add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_EQUAL);
				add_render_state(XBOX_D3DRS_ZWRITEENABLE, false);
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
				break;
			case _shader_state_depth_mode_default_opaque_write:
				add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
				add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
				add_render_state(XBOX_D3DRS_ZWRITEENABLE, true);
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
				break;
			case _shader_state_depth_mode_default_transparent:
				add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
				add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
				add_render_state(XBOX_D3DRS_ZWRITEENABLE, false);
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
				break;
			default:
				match_unreachable(THIS_FILE, 1756);
			}
		}
		else
		{
			if (state->depth_state.count > 0)
			{
				unsigned long depth_buffer_modes[k_shader_state_depth_buffer_mode_count] =
				{
					XBOX_D3DZB_TRUE,
					XBOX_D3DZB_USEW
				};
				s_shader_state_depth_state const *depth_state = TAG_BLOCK_GET_ELEMENT(&state->depth_state, 0, s_shader_state_depth_state);

				add_render_state(XBOX_D3DRS_ZENABLE, depth_buffer_modes[depth_state->mode]);
				add_render_state(XBOX_D3DRS_ZFUNC, compare_functions[depth_state->compare_function]);
				add_render_state(XBOX_D3DRS_ZWRITEENABLE, TEST_FLAG(depth_state->flags, _shader_state_depth_write_bit));
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
			}
			else
			{
				add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_FALSE);
				add_render_state(XBOX_D3DRS_ZBIAS, 0);
			}
		}

		if (state->alpha_test_state.count > 0)
		{
			s_shader_state_alpha_test_state const *alpha_test_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_test_state, 0, s_shader_state_alpha_test_state);
			unsigned long sample_alpha = 0;

			add_render_state(XBOX_D3DRS_ALPHATESTENABLE, TEST_FLAG(alpha_test_state->flags, _shader_state_alpha_test_enabled_bit));
			add_render_state(XBOX_D3DRS_ALPHAREF, PIN(alpha_test_state->reference, 0, UNSIGNED_CHAR_MAX));
			add_render_state(XBOX_D3DRS_ALPHAFUNC, compare_functions[alpha_test_state->compare_function]);

			if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_coverage_bit))
			{
				sample_alpha |= XBOX_D3DSAMPLEALPHA_TOCOVERAGE;
			}

			if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_one_bit))
			{
				sample_alpha |= XBOX_D3DSAMPLEALPHA_TOONE;
			}

			add_render_state(XBOX_D3DRS_SAMPLEALPHA, sample_alpha);
		}
		else
		{
			add_render_state(XBOX_D3DRS_ALPHATESTENABLE, false);
			add_render_state(XBOX_D3DRS_SAMPLEALPHA, 0);
		}

		if (state->cull_state.count > 0)
		{
			s_shader_state_cull_state const *cull_state = TAG_BLOCK_GET_ELEMENT(&state->cull_state, 0, s_shader_state_cull_state);

			add_render_state(XBOX_D3DRS_CULLMODE, cull_modes[cull_state->mode]);
			add_render_state(XBOX_D3DRS_FRONTFACE, front_faces[cull_state->front_face]);
		}
		else
		{
			add_render_state(XBOX_D3DRS_CULLMODE, XBOX_D3DCULL_CW);
			add_render_state(XBOX_D3DRS_FRONTFACE, XBOX_D3DFRONT_CW);
		}
	}

	for (long constant_index = 0; constant_index < state->constants.count; constant_index++)
	{
		s_shader_state_constant const *constant = TAG_BLOCK_GET_ELEMENT(&state->constants, constant_index, s_shader_state_constant);

		add_render_state_parameter(constant->constant, constant->source_parameter_name);
	}

	return true;
}

bool c_shader_postprocess_builder::build_texture_stage_states(void)
{
	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		s_shader_texture_state const *texture_state = &texture->state;

		if (!m_from_shader && !m_dynamic)
		{
			s_shader_texture_state_filter_state const *filter_state = NULL;
			bool default_anisotropy = false;
			bool default_mipmap_bias = false;
			bool default_maximum_mipmap_index = false;
			long address_mode = NONE;
			long mag_filter = NONE;
			long min_filter = NONE;
			long mip_filter = NONE;
			long coordinate_count = 0;
			unsigned long value;

			if (texture_state->filter_state.count > 0)
			{
				filter_state = TAG_BLOCK_GET_ELEMENT(&texture_state->filter_state, 0, s_shader_texture_state_filter_state);
			}

			switch (texture->mode)
			{
			case _pixel_shader_texture_mode_2d:
			case _pixel_shader_texture_mode_2d_dependent_ar:
			case _pixel_shader_texture_mode_2d_dependent_gb:
			case _pixel_shader_texture_mode_2d_bumpenv:
			case _pixel_shader_texture_mode_2d_bumpenv_luminance:
			case _pixel_shader_texture_mode_dot_product_2d:
			case _pixel_shader_texture_mode_dot_product_zw:
				coordinate_count = 2;
				break;
			case _pixel_shader_texture_mode_3d:
			case _pixel_shader_texture_mode_3d_brdf:
			case _pixel_shader_texture_mode_dot_product_3d:
				coordinate_count = 3;
				break;
			case _pixel_shader_texture_mode_cube_map:
			case _pixel_shader_texture_mode_dot_product_cube_map:
			case _pixel_shader_texture_mode_dot_reflect_diffuse:
			case _pixel_shader_texture_mode_dot_reflect_specular:
			case _pixel_shader_texture_mode_dot_reflect_specular_const:
				coordinate_count = 3;
				address_mode = XBOX_D3DTADDRESS_CLAMP;
				break;
			case _pixel_shader_texture_mode_passthrough:
			case _pixel_shader_texture_mode_texkill:
			case _pixel_shader_texture_mode_dot_product:
			case _pixel_shader_texture_mode_none:
				coordinate_count = 0;
				break;
			default:
				match_unreachable(THIS_FILE, 1903);
			}

			if (texture->source_extern != _shader_texture_extern_none)
			{
				address_mode = k_shader_texture_extern_definitions[texture->source_extern].address_mode;
				min_filter = k_shader_texture_extern_definitions[texture->source_extern].min_filter;
				default_anisotropy = true;
				default_mipmap_bias = true;
				default_maximum_mipmap_index = true;
				mag_filter = k_shader_texture_extern_definitions[texture->source_extern].mag_filter;
				mip_filter = k_shader_texture_extern_definitions[texture->source_extern].mip_filter;
			}

			for (long coordinate_index = 0; coordinate_index < coordinate_count; coordinate_index++)
			{
				if (address_mode != NONE)
				{
					add_texture_stage_state((word)texture_index, (byte)(XBOX_D3DTSS_ADDRESSU + coordinate_index), address_mode);
				}
				else if (texture_state->address_state.count > 0)
				{
					s_shader_texture_state_address_state const *address_state = TAG_BLOCK_GET_ELEMENT(&texture_state->address_state, 0, s_shader_texture_state_address_state);
					long source_address_mode = NONE;

					value = NONE;

					switch (coordinate_index)
					{
					case 0: source_address_mode = address_state->u_address_mode; break;
					case 1: source_address_mode = address_state->v_address_mode; break;
					case 2: source_address_mode = address_state->w_address_mode; break;
					default:
						match_unreachable(THIS_FILE, 1946);
					}

					switch (source_address_mode)
					{
					case _shader_texture_state_address_mode_wrap: value = XBOX_D3DTADDRESS_WRAP; break;
					case _shader_texture_state_address_mode_mirror: value = XBOX_D3DTADDRESS_MIRROR; break;
					case _shader_texture_state_address_mode_clamp: value = XBOX_D3DTADDRESS_CLAMP; break;
					case _shader_texture_state_address_mode_border: value = XBOX_D3DTADDRESS_BORDER; break;
					case _shader_texture_state_address_mode_clamp_to_edge: value = XBOX_D3DTADDRESS_CLAMPTOEDGE; break;
					default:
						match_unreachable(THIS_FILE, 1967);
					}

					add_texture_stage_state((word)texture_index, (byte)(XBOX_D3DTSS_ADDRESSU + coordinate_index), value);
				}
				else
				{
					add_texture_stage_state((word)texture_index, (byte)(XBOX_D3DTSS_ADDRESSU + coordinate_index), XBOX_D3DTADDRESS_WRAP);
				}
			}

			for (long filter_index = 0; filter_index < 3; filter_index++)
			{
				long state_index = NONE;
				long filter = NONE;

				value = NONE;

				switch (filter_index)
				{
				case 0:
					filter = filter_state ? filter_state->mag_filter : _shader_texture_state_filter_linear;
					value = mag_filter;
					state_index = XBOX_D3DTSS_MAGFILTER;
					break;
				case 1:
					filter = filter_state ? filter_state->min_filter : _shader_texture_state_filter_linear;
					value = min_filter;
					state_index = XBOX_D3DTSS_MINFILTER;
					break;
				case 2:
					filter = filter_state ? filter_state->mip_filter : _shader_texture_state_filter_linear;
					value = mip_filter;
					state_index = XBOX_D3DTSS_MIPFILTER;
					break;
				default:
					match_unreachable(THIS_FILE, 2003);
				}

				if (value == NONE)
				{
					switch (filter)
					{
					case _shader_texture_state_filter_none: value = XBOX_D3DTEXF_NONE; break;
					case _shader_texture_state_filter_point: value = XBOX_D3DTEXF_POINT; break;
					case _shader_texture_state_filter_linear: value = XBOX_D3DTEXF_LINEAR; break;
					case _shader_texture_state_filter_anisotropic: value = XBOX_D3DTEXF_ANISOTROPIC; break;
					case _shader_texture_state_filter_quincunx: value = XBOX_D3DTEXF_QUINCUNX; break;
					case _shader_texture_state_filter_gaussian_cubic: value = XBOX_D3DTEXF_GAUSSIANCUBIC; break;
					default:
						match_unreachable(THIS_FILE, 2031);
					}
				}

				add_texture_stage_state((word)texture_index, (byte)state_index, value);
			}

			value = 0;
			if (filter_state && !default_mipmap_bias)
			{
				value = *(unsigned long const *)&filter_state->mipmap_bias;
			}
			add_texture_stage_state((word)texture_index, XBOX_D3DTSS_MIPMAPLODBIAS, value);

			value = 0;
			if (filter_state && !default_maximum_mipmap_index)
			{
				value = filter_state->maximum_mipmap_index;
			}
			add_texture_stage_state((word)texture_index, XBOX_D3DTSS_MAXMIPLEVEL, value);

			value = 0;
			if (filter_state && !default_anisotropy)
			{
				switch (filter_state->anisotropy)
				{
				case _shader_texture_state_anisotropy_none: value = 1; break;
				case _shader_texture_state_anisotropy_2_tap: value = 2; break;
				case _shader_texture_state_anisotropy_3_tap: value = 3; break;
				case _shader_texture_state_anisotropy_4_tap: value = 4; break;
				default:
					match_unreachable(THIS_FILE, 2083);
				}
			}
			add_texture_stage_state((word)texture_index, XBOX_D3DTSS_MAXANISOTROPY, value);

			if (texture_state->kill_state.count > 0)
			{
				s_shader_texture_state_kill_state const *kill_state = TAG_BLOCK_GET_ELEMENT(&texture_state->kill_state, 0, s_shader_texture_state_kill_state);

				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_ALPHAKILL, TEST_FLAG(kill_state->flags, _shader_texture_state_alpha_kill_bit) ? XBOX_D3DTALPHAKILL_ENABLE : XBOX_D3DTALPHAKILL_DISABLE);

				switch (kill_state->colorkey_mode)
				{
				case _shader_texture_state_colorkey_mode_disabled:
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYOP, XBOX_D3DTCOLORKEYOP_DISABLE);
					break;
				case _shader_texture_state_colorkey_mode_zero_alpha:
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYOP, XBOX_D3DTCOLORKEYOP_ALPHA);
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYCOLOR, kill_state->colorkey_color);
					break;
				case _shader_texture_state_colorkey_mode_zero_argb:
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYOP, XBOX_D3DTCOLORKEYOP_RGBA);
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYCOLOR, kill_state->colorkey_color);
					break;
				case _shader_texture_state_colorkey_mode_kill:
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYOP, XBOX_D3DTCOLORKEYOP_KILL);
					add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYCOLOR, kill_state->colorkey_color);
					break;
				}
			}
			else
			{
				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_ALPHAKILL, XBOX_D3DTALPHAKILL_DISABLE);
				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORKEYOP, XBOX_D3DTCOLORKEYOP_DISABLE);
			}

			if (texture_state->misc_state.count > 0)
			{
				s_shader_texture_state_misc_state const *misc_state = TAG_BLOCK_GET_ELEMENT(&texture_state->misc_state, 0, s_shader_texture_state_misc_state);

				value = 0;
				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_BORDERCOLOR, misc_state->border_color);

				if (TEST_FLAG(misc_state->component_sign_flags, 0))
				{
					value |= XBOX_D3DTSIGN_RSIGNED;
				}

				if (TEST_FLAG(misc_state->component_sign_flags, 1))
				{
					value |= XBOX_D3DTSIGN_GSIGNED;
				}

				if (TEST_FLAG(misc_state->component_sign_flags, 2))
				{
					value |= XBOX_D3DTSIGN_BSIGNED;
				}

				if (TEST_FLAG(misc_state->component_sign_flags, 3))
				{
					value |= XBOX_D3DTSIGN_ASIGNED;
				}

				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORSIGN, value);
			}
			else
			{
				add_texture_stage_state((word)texture_index, XBOX_D3DTSS_COLORSIGN, 0);
			}
		}

		for (long constant_index = 0; constant_index < texture_state->constants.count; constant_index++)
		{
			s_shader_state_constant const *constant = TAG_BLOCK_GET_ELEMENT(&texture_state->constants, constant_index, s_shader_state_constant);

			add_texture_stage_state_parameter((byte)texture_index, constant->constant, constant->source_parameter_name);
		}
	}

	return true;
}

bool c_shader_postprocess_builder::build_textures(void)
{
	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		long parameter_index = find_bitmap_parameter(texture->source_parameter_name);
		bool from_shader = texture->source_parameter_name != 0 && parameter_index != NONE && texture->source_extern == _shader_texture_extern_none;
		bool dynamic = k_shader_texture_extern_definitions[texture->source_extern].dynamic || bitmap_is_dynamic(texture_index);

		if (from_shader == m_from_shader && dynamic == m_dynamic)
		{
			add_texture((word)texture_index, (char)parameter_index, texture->source_extern);
		}
	}

	return true;
}

bool c_shader_postprocess_builder::build_vertex_shader_constants(void)
{
	for (long constant_index = 0; constant_index < m_source_implementation->vertex_shader_constants.count; constant_index++)
	{
		s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
		s_shader_parameter const *shader_parameter = get_shader_parameter(constant->parameter_name);
		s_shader_template_parameter const *template_parameter = get_template_parameter(constant->parameter_name);
		s_shader_pass_parameter const *parameter = NULL;
		long parameter_index = NONE;

		switch (get_parameter_type_from_component_mask(constant->component_mask))
		{
		case _shader_parameter_type_value:
			parameter_index = find_value_parameter(constant->parameter_name);
			if (parameter_index != NONE)
			{
				parameter = m_value_parameters.get_element(parameter_index);
			}
			break;
		case _shader_parameter_type_color:
			parameter_index = find_color_parameter(constant->parameter_name);
			if (parameter_index != NONE)
			{
				parameter = m_color_parameters.get_element(parameter_index);
			}
			break;
		case _shader_parameter_type_bitmap:
			parameter_index = find_bitmap_parameter(constant->parameter_name);
			if (parameter_index != NONE)
			{
				parameter = m_bitmap_parameters.get_element(parameter_index);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 2272);
		}

		if (parameter_index != NONE)
		{
			bool use_shader = parameter->source_extern == 0;
			bool dynamic = use_shader ? parameter_is_dynamic(shader_parameter, template_parameter) : extern_is_dynamic(parameter->source_extern);
			bool from_shader = use_shader ? use_shader : extern_depends_on_shader(parameter->source_extern);

			if (from_shader == m_from_shader && dynamic == m_dynamic)
			{
				short scale_by_texture_stage = constant->scale_by_texture_stage - 1;

				if (scale_by_texture_stage != NONE)
				{
					if (scale_by_texture_stage < m_source_implementation->textures.count)
					{
						s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, scale_by_texture_stage, s_shader_pass_texture);
						short bitmap_parameter_index = find_bitmap_parameter(texture->source_parameter_name);

						if (bitmap_parameter_index != NONE)
						{
							for (long texture_index = 0; texture_index < m_gpu_state_reference->textures.count; texture_index++)
							{
								s_texture *gpu_texture = TAG_BLOCK_GET_ELEMENT(&m_gpu_state->textures, m_gpu_state_reference->textures.start_index + texture_index, s_texture);

								if (gpu_texture->parameter_index == bitmap_parameter_index)
								{
									gpu_texture->flags |= FLAG(_shader_postprocess_texture_scales_vertex_constant_bit);
								}
							}
						}
					}
					else
					{
						scale_by_texture_stage = NONE;
					}
				}

				switch (constant->register_bank)
				{
				case _shader_vertex_constant_bank_vn:
					add_vn_constant(constant->register_index, (short)parameter_index, constant->component_mask, scale_by_texture_stage);
					break;
				case _shader_vertex_constant_bank_cn:
					add_cn_constant(constant->register_index, (short)parameter_index, constant->component_mask, scale_by_texture_stage);
					break;
				default:
					match_unreachable(THIS_FILE, 2331);
				}
			}
		}
	}

	return true;
}

bool c_shader_postprocess_builder::build_shader_parameters(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state)
{
	match_assert(THIS_FILE, 2355, m_level_of_detail!=NULL);
	match_assert(THIS_FILE, 2356, m_shader_implementation!=NULL);

	tag_block_index_new(m_shader_implementation->bitmaps, m_level_of_detail->bitmaps);
	tag_block_index_new(m_shader_implementation->bitmap_transforms, m_level_of_detail->bitmap_transforms);
	tag_block_index_new(m_shader_implementation->bitmap_transform_overlays, m_level_of_detail->bitmap_transform_overlays);
	tag_block_index_new(m_shader_implementation->values, m_level_of_detail->values);
	tag_block_index_new(m_shader_implementation->value_overlays, m_level_of_detail->value_overlays);
	tag_block_index_new(m_shader_implementation->colors, m_level_of_detail->colors);
	tag_block_index_new(m_shader_implementation->color_overlays, m_level_of_detail->color_overlays);
	tag_block_index_new(m_shader_implementation->vertex_shader_constants, m_level_of_detail->vertex_shader_constants);

	m_dynamic_value_flags = 0;
	m_dynamic_color_flags = 0;
	m_dynamic_bitmap_flags = 0;

	build_values();
	build_colors();
	build_bitmaps();
	build_constant_vertex_shader_constants(gpu_state, constant_state, dynamic_state);

	return true;
}

void c_shader_postprocess_builder::build_values(void)
{
	for (long parameter_index = 0; parameter_index < m_value_parameters.size(); parameter_index++)
	{
		s_shader_pass_parameter const *value_parameter = m_value_parameters.get_element(parameter_index);
		s_shader_parameter const *shader_parameter = get_shader_parameter(value_parameter->name, value_parameter->type);
		s_shader_template_parameter const *template_parameter = get_template_parameter(value_parameter->name, value_parameter->type);

		if (parameter_is_dynamic(shader_parameter, template_parameter))
		{
			s_shader_postprocess_value_overlay *overlay = tag_block_index_add_element<s_shader_postprocess_value_overlay>(&m_level_of_detail->value_overlays, m_shader_implementation->value_overlays);
			s_shader_animation_property const *animation_property;

			match_assert(THIS_FILE, 2392, overlay!=NULL);

			animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, 0, s_shader_animation_property);
			SET_FLAG(m_dynamic_value_flags, parameter_index, true);
			overlay->parameter_index = (char)parameter_index;
			overlay->input_name = animation_property->input_name;
			overlay->range_name = animation_property->range_name;
			overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
			overlay->function.duplicate(&animation_property->function);
		}
		else if (value_parameter->source_extern == 0)
		{
			s_shader_postprocess_value *parameter = tag_block_index_add_element<s_shader_postprocess_value>(&m_level_of_detail->values, m_shader_implementation->values);

			match_assert(THIS_FILE, 2407, parameter!=NULL);

			SET_FLAG(m_dynamic_value_flags, parameter_index, false);
			parameter->parameter_index = (char)parameter_index;
			parameter->value = get_value(shader_parameter, template_parameter, value_parameter);
		}
		else
		{
			SET_FLAG(m_dynamic_value_flags, parameter_index, true);
		}
	}
}

void c_shader_postprocess_builder::build_colors(void)
{
	for (long parameter_index = 0; parameter_index < m_color_parameters.size(); parameter_index++)
	{
		s_shader_pass_parameter const *color_parameter = m_color_parameters.get_element(parameter_index);
		s_shader_parameter const *shader_parameter = get_shader_parameter(color_parameter->name, color_parameter->type);
		s_shader_template_parameter const *template_parameter = get_template_parameter(color_parameter->name, color_parameter->type);

		if (parameter_is_dynamic(shader_parameter, template_parameter))
		{
			s_shader_postprocess_color_overlay *overlay = tag_block_index_add_element<s_shader_postprocess_color_overlay>(&m_level_of_detail->color_overlays, m_shader_implementation->color_overlays);
			s_shader_animation_property const *animation_property;

			match_assert(THIS_FILE, 2433, overlay!=NULL);

			animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, 0, s_shader_animation_property);
			SET_FLAG(m_dynamic_color_flags, parameter_index, true);
			overlay->parameter_index = (char)parameter_index;
			overlay->input_name = animation_property->input_name;
			overlay->range_name = animation_property->range_name;
			overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
			overlay->function.duplicate(&animation_property->function);
		}
		else if (color_parameter->source_extern == 0)
		{
			s_shader_postprocess_color *parameter = tag_block_index_add_element<s_shader_postprocess_color>(&m_level_of_detail->colors, m_shader_implementation->colors);

			match_assert(THIS_FILE, 2448, parameter!=NULL);

			SET_FLAG(m_dynamic_color_flags, parameter_index, false);
			parameter->parameter_index = (char)parameter_index;
			get_color(shader_parameter, template_parameter, color_parameter, &parameter->color);
		}
		else
		{
			SET_FLAG(m_dynamic_color_flags, parameter_index, true);
		}
	}
}

void c_shader_postprocess_builder::build_bitmaps(void)
{
	for (long parameter_index = 0; parameter_index < m_bitmap_parameters.size(); parameter_index++)
	{
		s_shader_pass_parameter const *bitmap_parameter = m_bitmap_parameters.get_element(parameter_index);
		s_shader_parameter const *shader_parameter = get_shader_parameter(bitmap_parameter->name, bitmap_parameter->type);
		s_shader_template_parameter const *template_parameter = get_template_parameter(bitmap_parameter->name, bitmap_parameter->type);
		s_shader_postprocess_bitmap *bitmap = tag_block_index_add_element<s_shader_postprocess_bitmap>(&m_level_of_detail->bitmaps, m_shader_implementation->bitmaps);
		unsigned long transform_flags = 0;

		bitmap->parameter_index = (char)parameter_index;
		bitmap->bitmap_group_index = get_bitmap(shader_parameter, template_parameter, bitmap_parameter);
		bitmap->flags = 0;

		if (bitmap->bitmap_group_index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);
			bitmap_data const *data = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, 0, bitmap_data);

			bitmap->log_bitmap_dimension = log((real)MAX(data->width, data->height)) * k_natural_log_2;
		}
		else
		{
			bitmap->log_bitmap_dimension = 0.0f;
		}

		SET_FLAG(m_dynamic_bitmap_flags, parameter_index, false);

		if (TEST_FLAG(bitmap_parameter->flags, _shader_pass_parameter_no_bitmap_lod_bit))
		{
			bitmap->flags |= FLAG(_shader_postprocess_bitmap_no_lod_bit);
		}

		if (bitmap->bitmap_group_index != NONE)
		{
			bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);

			if (group->type != _bitmap_group_type_2d_textures && group->type != _bitmap_group_type_sprites)
			{
				bitmap->flags |= FLAG(_shader_postprocess_bitmap_no_lod_bit);
			}
		}

		if (shader_parameter && template_parameter && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property_allowed(animation_property->type, template_parameter))
				{
					long transform_type = get_bitmap_transform_type(animation_property->type);

					if (transform_type != NONE)
					{
						SET_FLAG(transform_flags, transform_type, true);

						if (animation_property->function.is_constant())
						{
							real value = animation_property->function.map_to_output_range(animation_property->function.evaluate(0.0f, 0.0f));

							add_bitmap_transform((char)parameter_index, (byte)transform_type, value);

							if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
							{
								add_bitmap_transform((char)parameter_index, _shader_bitmap_transform_type_scale_y, value);
								add_bitmap_transform((char)parameter_index, _shader_bitmap_transform_type_scale_z, value);
								transform_flags |= FLAG(_shader_bitmap_transform_type_scale_y) | FLAG(_shader_bitmap_transform_type_scale_z);
							}
						}
						else
						{
							s_shader_postprocess_bitmap_transform_overlay *overlay = tag_block_index_add_element<s_shader_postprocess_bitmap_transform_overlay>(&m_level_of_detail->bitmap_transform_overlays, m_shader_implementation->bitmap_transform_overlays);

							match_assert(THIS_FILE, 2538, overlay!=NULL);

							overlay->parameter_index = (char)parameter_index;
							overlay->transform_index = (byte)transform_type;
							overlay->animation_property_type = (byte)bitmap_parameter->type;
							overlay->input_name = animation_property->input_name;
							overlay->range_name = animation_property->range_name;
							overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
							overlay->function.duplicate(&animation_property->function);

							if (overlay->transform_index != _shader_bitmap_transform_type_bitmap_index)
							{
								SET_FLAG(m_dynamic_bitmap_flags, parameter_index, true);
							}

							if (transform_type >= _shader_bitmap_transform_type_scale_x && transform_type <= _shader_bitmap_transform_type_scale_z)
							{
								bitmap->flags |= FLAG(_shader_postprocess_bitmap_no_lod_bit);
							}

							if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
							{
								overlay = tag_block_index_add_element<s_shader_postprocess_bitmap_transform_overlay>(&m_level_of_detail->bitmap_transform_overlays, m_shader_implementation->bitmap_transform_overlays);

								match_assert(THIS_FILE, 2562, overlay!=NULL);

								overlay->parameter_index = (char)parameter_index;
								overlay->transform_index = _shader_bitmap_transform_type_scale_y;
								overlay->animation_property_type = (byte)bitmap_parameter->type;
								overlay->input_name = animation_property->input_name;
								overlay->range_name = animation_property->range_name;
								overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
								overlay->function.duplicate(&animation_property->function);
								SET_FLAG(transform_flags, _shader_bitmap_transform_type_scale_y, true);

								overlay = tag_block_index_add_element<s_shader_postprocess_bitmap_transform_overlay>(&m_level_of_detail->bitmap_transform_overlays, m_shader_implementation->bitmap_transform_overlays);

								match_assert(THIS_FILE, 2574, overlay!=NULL);

								overlay->parameter_index = (char)parameter_index;
								overlay->transform_index = _shader_bitmap_transform_type_scale_z;
								overlay->animation_property_type = (byte)bitmap_parameter->type;
								overlay->input_name = animation_property->input_name;
								overlay->range_name = animation_property->range_name;
								overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
								overlay->function.duplicate(&animation_property->function);
								SET_FLAG(transform_flags, _shader_bitmap_transform_type_scale_z, true);
							}
						}
					}
				}
			}
		}

		for (long transform_type = _shader_bitmap_transform_type_scale_x; transform_type <= _shader_bitmap_transform_type_scale_z; transform_type++)
		{
			if (!TEST_FLAG(transform_flags, transform_type))
			{
				add_bitmap_transform((char)parameter_index, (byte)transform_type, get_default_bitmap_transform(template_parameter, transform_type));
			}
		}
	}
}

void c_shader_postprocess_builder::build_constant_vertex_shader_constants(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *dynamic_state)
{
	unsigned long dynamic_flags[k_shader_vertex_constant_bank_count] = { 0, 0 };
	unsigned long constant_flags[k_shader_vertex_constant_bank_count] = { 0, 0 };
	long first_register_indices[k_shader_vertex_constant_bank_count] = { 0, 0 };
	s_shader_bitmap_transform bitmap_transforms[LONG_BITS];
	real values[LONG_BITS];
	real_rgb_color colors[LONG_BITS];

	for (long constant_index = 0; constant_index < m_source_implementation->vertex_shader_constants.count; constant_index++)
	{
		s_shader_pass_constant const *constant = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
		long parameter_index;

		SET_FLAG(constant_flags[constant->register_bank], first_register_indices[constant->register_bank] + constant->register_index, true);

		switch (get_parameter_type_from_component_mask(constant->component_mask))
		{
		case _shader_parameter_type_bitmap:
			parameter_index = find_bitmap_parameter(constant->parameter_name);
			if (parameter_index != NONE && TEST_FLAG(m_dynamic_bitmap_flags, parameter_index))
			{
				SET_FLAG(dynamic_flags[constant->register_bank], first_register_indices[constant->register_bank] + constant->register_index, true);
			}
			else if (constant->scale_by_texture_stage != 0)
			{
				SET_FLAG(dynamic_flags[constant->register_bank], first_register_indices[constant->register_bank] + constant->register_index, true);
			}
			break;
		case _shader_parameter_type_value:
			parameter_index = find_value_parameter(constant->parameter_name);
			if (parameter_index != NONE && TEST_FLAG(m_dynamic_value_flags, parameter_index))
			{
				SET_FLAG(dynamic_flags[constant->register_bank], first_register_indices[constant->register_bank] + constant->register_index, true);
			}
			break;
		case _shader_parameter_type_color:
			parameter_index = find_color_parameter(constant->parameter_name);
			if (parameter_index != NONE && TEST_FLAG(m_dynamic_color_flags, parameter_index))
			{
				SET_FLAG(dynamic_flags[constant->register_bank], first_register_indices[constant->register_bank] + constant->register_index, true);
			}
			break;
		default:
			match_unreachable(THIS_FILE, 2654);
		}
	}

	csmemset(bitmap_transforms, 0, sizeof(bitmap_transforms));
	csmemset(values, 0, sizeof(values));
	csmemset(colors, 0, sizeof(colors));
	get_parameter_values(bitmap_transforms, values, colors);

	for (long bank_index = 0; bank_index < k_shader_vertex_constant_bank_count; bank_index++)
	{
		unsigned long used_constant_flags = 0;
		tag_block *constants;
		s_tag_block_index *constant_constants;
		s_tag_block_index *dynamic_constants;

		if (bank_index == _shader_vertex_constant_bank_vn)
		{
			constants = &gpu_state->vn_constants;
			constant_constants = &constant_state->vn_constants;
			dynamic_constants = &dynamic_state->vn_constants;
		}
		else
		{
			constants = &gpu_state->cn_constants;
			constant_constants = &constant_state->cn_constants;
			dynamic_constants = &dynamic_state->cn_constants;
		}

		for (long register_index = 0; register_index < LONG_BITS && constant_flags[bank_index]; register_index++)
		{
			if (TEST_FLAG(constant_flags[bank_index], register_index) && !TEST_FLAG(dynamic_flags[bank_index], register_index))
			{
				s_vertex_shader_constant const *constant = (s_vertex_shader_constant const *)constants->address + constant_constants->start_index;
				real_vector4d data = { 0.0f, 0.0f, 0.0f, 0.0f };
				s_shader_vertex_shader_constant *vertex_shader_constant;

				for (long constant_index = 0; constant_index < constant_constants->count; constant++, constant_index++)
				{
					if ((char)constant->register_index == register_index)
					{
						evaluate_vertex_shader_constant(constant, bitmap_transforms, values, colors, &data);
						SET_FLAG(used_constant_flags, constant_index, true);
					}
				}

				SET_FLAG(constant_flags[bank_index], register_index, false);

				vertex_shader_constant = tag_block_index_add_element<s_shader_vertex_shader_constant>(&m_level_of_detail->vertex_shader_constants, m_shader_implementation->vertex_shader_constants);
				vertex_shader_constant->register_bank = (byte)bank_index;
				vertex_shader_constant->register_index = (byte)register_index;
				vertex_shader_constant->data = data;
			}
		}

		while (used_constant_flags)
		{
			long constant_index = least_significant_bit(used_constant_flags);

			tag_block_delete_element(constants, constant_index);
			constant_constants->count--;
			dynamic_constants->start_index--;
			SET_FLAG(used_constant_flags, constant_index, false);
			used_constant_flags >>= 1;
		}
	}
}

bool c_shader_postprocess_builder::build_externs(void)
{
	if (m_pass_postprocess_implementation)
	{
		build_extern_list(&m_value_parameters, &m_pass_postprocess_implementation->value_externs, m_pass_postprocess_implementation->required_value_externs, _shader_extern_type_value);
		build_extern_list(&m_color_parameters, &m_pass_postprocess_implementation->color_externs, m_pass_postprocess_implementation->required_color_externs, _shader_extern_type_color);
		build_extern_list(&m_switch_parameters, &m_pass_postprocess_implementation->switch_externs, m_pass_postprocess_implementation->required_switch_externs, _shader_extern_type_switch);
	}

	return true;
}

/* nothing calls this one, its name is a guess */
bool c_shader_postprocess_builder::build_vertex_shader(void)
{
	return true;
}

bool c_shader_postprocess_builder::build_pixel_shader(void)
{
	bool success;

	match_assert(THIS_FILE, 2738, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 2739, m_pass_postprocess_implementation!=NULL);

	csmemset(m_pass_postprocess_implementation->pixel_shader, 0, sizeof(m_pass_postprocess_implementation->pixel_shader));

	success = build_pixel_shader_texture_modes();
	success = success && build_pixel_shader_combiners();

	return success;
}

void c_shader_postprocess_builder::get_parameter_values(s_shader_bitmap_transform *bitmap_transforms, real *values, real_rgb_color *colors) const
{
	s_shader_postprocess_bitmap_transform const *bitmap_transform;
	s_shader_postprocess_value const *value;
	s_shader_postprocess_color const *color;

	match_assert(THIS_FILE, 2756, m_level_of_detail!=NULL);
	match_assert(THIS_FILE, 2757, m_shader_implementation!=NULL);

	bitmap_transform = (s_shader_postprocess_bitmap_transform const *)m_level_of_detail->bitmap_transforms.address + m_shader_implementation->bitmap_transforms.start_index;
	value = (s_shader_postprocess_value const *)m_level_of_detail->values.address + m_shader_implementation->values.start_index;
	color = (s_shader_postprocess_color const *)m_level_of_detail->colors.address + m_shader_implementation->colors.start_index;

	for (long index = 0; index < m_shader_implementation->bitmap_transforms.count; index++)
	{
		bitmap_transforms[(byte)bitmap_transform->parameter_index].n[bitmap_transform->bitmap_transform_index] = bitmap_transform->value;
		bitmap_transform++;
	}

	for (long index = 0; index < m_shader_implementation->values.count; index++)
	{
		values[(byte)value->parameter_index] = value->value;
		value++;
	}

	for (long index = 0; index < m_shader_implementation->colors.count; index++)
	{
		colors[(byte)color->parameter_index] = color->color;
		color++;
	}
}

void c_shader_postprocess_builder::evaluate_vertex_shader_constant(s_vertex_shader_constant const *constant, s_shader_bitmap_transform const *bitmap_transforms, real const *values, real_rgb_color const *colors, real_vector4d *result) const
{
	if (constant->component_mask < _shader_component_mask_x_uniform_scale)
	{
		if (constant->component_mask != _shader_component_mask_xyz_rgb_color)
		{
			result->n[constant->component_mask] = values[(byte)constant->parameter_index];
		}
		else
		{
			*(real_rgb_color *)result = colors[(byte)constant->parameter_index];
		}
	}
	else
	{
		s_shader_bitmap_transform const *bitmap_transform = &bitmap_transforms[(byte)constant->parameter_index];
		real rotation_sine = 0.0f;
		real rotation_cosine = 1.0f;
		real scale_x = bitmap_transform->scale.i;
		real scale_y = bitmap_transform->scale.j;
		real_matrix4x3 matrix;

		csmemset(&matrix, 0, sizeof(matrix));

		if (!(fabs(bitmap_transform->rotation_angle) < k_real_epsilon))
		{
			rotation_sine = (real)sin(bitmap_transform->rotation_angle * k_2pi);
			rotation_cosine = (real)cos(bitmap_transform->rotation_angle * k_2pi);
		}

		matrix.forward.i = scale_x * rotation_cosine;
		matrix.left.i = -(scale_x * rotation_sine);
		matrix.position.x = (1.0f - rotation_cosine + rotation_sine) * scale_x * 0.5f + bitmap_transform->translation.i;
		matrix.forward.j = scale_y * rotation_sine;
		matrix.left.j = scale_y * rotation_cosine;
		matrix.position.y = (1.0f - rotation_cosine - rotation_sine) * scale_y * 0.5f + bitmap_transform->translation.j;
		matrix.up.k = bitmap_transform->scale.k;
		matrix.position.z = bitmap_transform->translation.k;

		switch (constant->component_mask)
		{
		case _shader_component_mask_x_uniform_scale:
		case _shader_component_mask_y_uniform_scale:
		case _shader_component_mask_z_uniform_scale:
		case _shader_component_mask_w_uniform_scale:
			result->n[constant->component_mask - _shader_component_mask_x_uniform_scale] = matrix.forward.i;
			break;
		case _shader_component_mask_xy_2d_scale:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			break;
		case _shader_component_mask_zw_2d_scale:
			result->k = matrix.forward.i;
			result->l = matrix.left.j;
			break;
		case _shader_component_mask_xy_2d_translation:
			result->i = matrix.position.x;
			result->j = matrix.position.y;
			break;
		case _shader_component_mask_zw_2d_translation:
			result->k = matrix.position.x;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			result->k = matrix.position.x;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.i;
			result->k = 0.0f;
			result->l = matrix.position.x;
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			result->i = matrix.forward.j;
			result->j = matrix.left.j;
			result->k = 0.0f;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyz_3d_scale:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			result->k = matrix.up.k;
			break;
		case _shader_component_mask_xyz_3d_translation:
			result->i = matrix.position.x;
			result->j = matrix.position.y;
			result->k = matrix.position.z;
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.i;
			result->k = matrix.up.i;
			result->l = matrix.position.x;
			break;
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
			result->i = matrix.forward.j;
			result->j = matrix.left.j;
			result->k = matrix.up.j;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			result->i = matrix.forward.k;
			result->j = matrix.left.k;
			result->k = matrix.up.k;
			result->l = matrix.position.z;
			break;
		default:
			match_unreachable(THIS_FILE, 2912);
		}
	}
}

bool c_shader_postprocess_builder::build_pixel_shader_texture_modes(void)
{
	long texture_modes[k_pixel_shader_texture_stage_count] = { NONE, NONE, NONE, NONE };
	long dot_mappings[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };
	long input_stages[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };

	match_assert(THIS_FILE, 2923, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 2924, m_pass_postprocess_implementation!=NULL);

	if (m_source_implementation->pixel_shader_code.size > 1)
	{
		for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
		{
			s_shader_pass_texture *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);

			texture_modes[texture_index] = texture->mode;
			dot_mappings[texture_index] = texture->dot_mapping;
			input_stages[texture_index] = texture->input_stage;
			texture->bitmap_type = (word)shader_bitmap_type_from_texture_mode(texture->mode);
		}
	}

	build_pixel_shader_texture_stages(texture_modes, dot_mappings, input_stages, (XBOX_D3DPixelShaderDef *)m_pass_postprocess_implementation->pixel_shader);

	return true;
}

static long read_pixel_shader_code_line(tag_data const *code_data, long *code_offset, char *code_line, long code_line_size, long *line_index, char **argument_ptr, char **remaining_ptr)
{
	match_assert(THIS_FILE, 3004, code_data);
	match_assert(THIS_FILE, 3005, code_offset);
	match_assert(THIS_FILE, 3006, code_line);
	match_assert(THIS_FILE, 3007, code_line_size>0);
	match_assert(THIS_FILE, 3008, line_index);
	match_assert(THIS_FILE, 3009, argument_ptr);
	match_assert(THIS_FILE, 3010, remaining_ptr);

	*argument_ptr = NULL;
	*remaining_ptr = NULL;

	bool done = false;

	while (!done)
	{
		if (*code_offset >= code_data->size)
		{
			return _pixel_shader_code_line_end;
		}

		char const *code = (char const *)code_data->address;
		long start_offset = *code_offset;
		long current_offset;
		bool code_found = false;
		long infloop_check = 0;

		while (start_offset < code_data->size && (code[start_offset] == ' ' || code[start_offset] == '\t' || code[start_offset] == '\n' || code[start_offset] == '\r' || code[start_offset] == '\0'))
		{
			if (code[start_offset] == '\n')
			{
				(*line_index)++;
			}

			start_offset++;

			match_assert(THIS_FILE, 3037, ++infloop_check<16*KILO);
		}

		current_offset = start_offset;

		while (current_offset < code_data->size)
		{
			char character = code[current_offset];

			if (character == '\n' || character == '\r' || character == '\0')
			{
				break;
			}

			if (character != ' ' && character != '\t')
			{
				code_found = true;
			}

			current_offset++;

			match_assert(THIS_FILE, 3059, ++infloop_check<16*KILO);
		}

		if (code_found)
		{
			long length = current_offset - start_offset;

			match_assert(THIS_FILE, 3067, current_offset>start_offset);
			match_assert(THIS_FILE, 3068, length<code_line_size);

			csmemset(code_line, 0, code_line_size);
			csmemcpy(code_line, code + start_offset, MIN(length, code_line_size - 1));
		}

		while (current_offset < code_data->size && (code[current_offset] == '\n' || code[current_offset] == '\r' || code[current_offset] == '\0'))
		{
			if (code[current_offset] == '\n')
			{
				(*line_index)++;
			}

			current_offset++;

			match_assert(THIS_FILE, 3085, ++infloop_check<16*KILO);
		}

		*code_offset = current_offset;

		if (code_line[0] == '#')
		{
			char *directive = strtok_debug(code_line + 1, " \t");

			if (directive)
			{
				for (long line_type = 0; line_type < k_pixel_shader_code_line_count; line_type++)
				{
					if (strcmp(directive, g_pixel_shader_code_line_names[line_type]) == 0)
					{
						*argument_ptr = strtok_debug(NULL, " \t");
						*remaining_ptr = strtok_debug(NULL, "");

						return line_type;
					}
				}
			}

			done = true;
		}
		else
		{
			if (code_line[0] == '/' && code_line[1] == '/')
			{
				return _pixel_shader_code_line_comment;
			}

			return _pixel_shader_code_line_code;
		}
	}

	return NONE;
}

bool pixel_shader_permutation_compare(s_pixel_shader_permutation const *a, s_pixel_shader_permutation const *b, void const *data)
{
	return a->enum_index > b->enum_index;
}

bool c_shader_postprocess_builder::build_pixel_shader_combiners(void)
{
	bool success = true;

	match_assert(THIS_FILE, 3151, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 3152, m_pass_postprocess_implementation!=NULL);

	if (m_source_implementation->pixel_shader_code.size > 1)
	{
		long code_offset = 0;
		long line_index = 0;
		long register_pointer_count = 0;
		bool code_started = false;
		bool force_fragmented = false;
		bool finished = false;
		XBOX_D3DPixelShaderDef pixel_shader;
		s_parse_register_ptr register_pointers[_parse_register_maximum_user_defined_count];
		s_parse_combiner combiners[k_maximum_parse_combiners];
		s_pixel_shader_fragment *current_fragment;
		s_pixel_shader_permutation *current_permutation;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		long fragment_index = tag_block_add_element(&m_pass_postprocess_implementation->ps_fragments);
		s_pixel_shader_fragment *fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, fragment_index, s_pixel_shader_fragment);

		current_fragment = fragment;
		fragment->switch_parameter_index = NONE;

		match_assert(THIS_FILE, 3175, m_pass_postprocess_implementation->ps_permutations.count<(1<<k_tag_block_index_start_bits)-1);
		match_assert(THIS_FILE, 3176, m_pass_postprocess_implementation->ps_combiners.count<(1<<k_tag_block_index_start_bits)-1);
		match_assert(THIS_FILE, 3177, m_pass_postprocess_implementation->ps_constants.count<(1<<k_tag_block_index_start_bits)-1);

		fragment->permutations.start_index = m_pass_postprocess_implementation->ps_permutations.count;
		fragment->permutations.count = 0;
		current_permutation = tag_block_index_add_element<s_pixel_shader_permutation>(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations);
		current_permutation->enum_index = NONE;
		current_permutation->combiners.count = 0;
		current_permutation->combiners.start_index = m_pass_postprocess_implementation->ps_combiners.count;
		current_permutation->constants.count = 0;
		current_permutation->constants.start_index = m_pass_postprocess_implementation->ps_constants.count;

		while (success)
		{
			char code_buffer[16 * KILO] = "";
			char code_line[512];
			long code_buffer_offset = 0;
			char *argument = NULL;
			char *remaining = NULL;
			long line_type = NONE;

			while (success)
			{
				line_type = read_pixel_shader_code_line(&m_source_implementation->pixel_shader_code, &code_offset, code_line, sizeof(code_line), &line_index, &argument, &remaining);

				if (line_type == _pixel_shader_code_line_comment)
				{
					if (code_buffer_offset <= 0)
					{
						break;
					}
				}
				else if (line_type == _pixel_shader_code_line_code)
				{
					_snprintf(&code_buffer[code_buffer_offset], sizeof(code_buffer) - code_buffer_offset, "%s\n", code_line);
					code_buffer_offset += strlen(code_line) + 1;

					match_assert(THIS_FILE, 3224, code_buffer_offset<sizeof(code_buffer));
				}
				else
				{
					break;
				}
			}

			if (code_buffer_offset > 0)
			{
				long combiner_count = 0;
				long combiner_index;

				if (!parse_pixel_shader(m_name, code_buffer, register_pointers, register_pointer_count, line_index, combiners, &combiner_count, false))
				{
					success = false;
					break;
				}

				::build_pixel_shader(combiners, combiner_count, &pixel_shader);

				if (current_permutation)
				{
					for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
					{
						s_pixel_shader_combiner *combiner = tag_block_index_add_element<s_pixel_shader_combiner>(&m_pass_postprocess_implementation->ps_combiners, current_permutation->combiners);

						*(unsigned long *)combiner->color_register_pointer_indices = 0;
						*(unsigned long *)combiner->alpha_register_pointer_indices = 0;

						if (combiners[combiner_index].general_combiner_flag)
						{
							match_assert(THIS_FILE, 3267, !combiners[combiner_index].final_combiner_flag);

							combiner->rgb_inputs = pixel_shader.PSRGBInputs[combiner_index];
							combiner->rgb_outputs = pixel_shader.PSRGBOutputs[combiner_index];
							combiner->alpha_inputs = pixel_shader.PSAlphaInputs[combiner_index];
							combiner->alpha_outputs = pixel_shader.PSAlphaOutputs[combiner_index];
							combiner->constant0 = pixel_shader.PSConstant0[combiner_index];
							combiner->constant1 = pixel_shader.PSConstant1[combiner_index];
							combiner->color_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].A_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].B_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].C_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].D_register[_parse_channel_color]);
							combiner->alpha_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].A_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].B_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].C_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].D_register[_parse_channel_alpha]);
						}
						else
						{
							match_assert(THIS_FILE, 3287, combiners[combiner_index].final_combiner_flag);
							match_assert(THIS_FILE, 3288, combiner_index==(combiner_count - 1));

							current_permutation->flags |= FLAG(_pixel_shader_permutation_has_final_combiner_bit);
							combiner->rgb_inputs = pixel_shader.PSFinalCombinerInputsABCD;
							combiner->rgb_outputs = 0;
							combiner->alpha_inputs = pixel_shader.PSFinalCombinerInputsEFG;
							combiner->alpha_outputs = 0;
							combiner->constant0 = pixel_shader.PSFinalCombinerConstant0;
							combiner->constant1 = pixel_shader.PSFinalCombinerConstant1;
							combiner->color_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_A_register);
							combiner->color_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_B_register);
							combiner->color_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_C_register);
							combiner->color_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_D_register);
							combiner->alpha_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_E_register);
							combiner->alpha_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_F_register);
							combiner->alpha_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_alpha_register);
							combiner->alpha_register_pointer_indices[3] = 0;
						}
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected code", m_name, line_index);
					success = false;
				}

				for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
				{
					s_parse_combiner const *parse_combiner = &combiners[combiner_index];

					for (long constant_index = 0; constant_index < 2; constant_index++)
					{
						for (long component_index = 0; component_index < 4; component_index++)
						{
							char const *parameter_name = constant_index == 0 ? parse_combiner->C0_color_component_names[component_index] : parse_combiner->C1_color_component_names[component_index];
							long value_function = constant_index == 0 ? parse_combiner->C0_color_component_functions[component_index] : parse_combiner->C1_color_component_functions[component_index];

							if (parameter_name[0] != '\0')
							{
								long parameter_index = find_value_parameter(string_id_new(parameter_name));

								if (parameter_index != NONE)
								{
									s_pixel_shader_constant *constant;

									match_assert(THIS_FILE, 3351, current_permutation);

									constant = tag_block_index_add_element<s_pixel_shader_constant>(&m_pass_postprocess_implementation->ps_constants, current_permutation->constants);

									match_assert(THIS_FILE, 3356, combiner_index<_shader_pass_pixel_shader_register_bank_final_combiner || parse_combiner->final_combiner_flag);

									constant->parameter_index = (char)parameter_index;
									constant->combiner_index = (byte)(parse_combiner->final_combiner_flag ? _shader_pass_pixel_shader_register_bank_final_combiner : combiner_index);
									constant->register_index = (byte)constant_index;
									constant->component_mask = (byte)component_index;
									constant->value_function = (byte)value_function;
									constant->flags = 0;
									SET_FLAG(current_permutation->value_parameter_flags, parameter_index, true);
								}
								else
								{
									error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): parameter \"%s\" not found (type= VALUE)", m_name, line_index, parameter_name);
									success = false;
								}
							}
						}

						char const *parameter_name = constant_index == 0 ? parse_combiner->C0_color_name : parse_combiner->C1_color_name;
						long value_function = constant_index == 0 ? parse_combiner->C0_color_function : parse_combiner->C1_color_function;

						if (parameter_name[0] != '\0')
						{
							long parameter_index = find_color_parameter(string_id_new(parameter_name));

							if (parameter_index != NONE)
							{
								s_pixel_shader_constant *constant;

								match_assert(THIS_FILE, 3395, current_permutation);

								constant = tag_block_index_add_element<s_pixel_shader_constant>(&m_pass_postprocess_implementation->ps_constants, current_permutation->constants);

								match_assert(THIS_FILE, 3400, combiner_index<_shader_pass_pixel_shader_register_bank_final_combiner || parse_combiner->final_combiner_flag);

								constant->parameter_index = (char)parameter_index;
								constant->combiner_index = (byte)(parse_combiner->final_combiner_flag ? _shader_pass_pixel_shader_register_bank_final_combiner : combiner_index);
								constant->register_index = (byte)constant_index;
								constant->component_mask = _shader_component_mask_xyz_rgb_color;
								constant->value_function = (byte)value_function;
								constant->flags = 0;
								SET_FLAG(current_permutation->color_parameter_flags, parameter_index, true);

								if (m_color_parameters.get_element(parameter_index)->source_extern != 0)
								{
									SET_FLAG(constant->flags, _pixel_shader_constant_scale_bias_bit, BIT_VECTOR_TEST_FLAG(k_vector_colors, get_remapped_extern_index(m_color_parameters.get_element(parameter_index)->source_extern)));
								}
							}
							else
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): parameter \"%s\" not found (type= COLOR)", m_name, line_index, parameter_name);
								success = false;
							}
						}
					}
				}
			}

			if (line_type != _pixel_shader_code_line_define_register_pointer && line_type != _pixel_shader_code_line_comment)
			{
				code_started = true;
			}

			switch (line_type)
			{
			case _pixel_shader_code_line_switch:
				if (argument && argument[0] == '$' && argument[1] != '\0' && current_fragment->switch_parameter_index == NONE)
				{
					long fragment_index = tag_block_add_element(&m_pass_postprocess_implementation->ps_fragments);
					fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, fragment_index, s_pixel_shader_fragment);

					current_fragment = fragment;
					fragment->switch_parameter_index = NONE;

					match_assert(THIS_FILE, 3460, m_pass_postprocess_implementation->ps_permutations.count<(1<<k_tag_block_index_start_bits)-1);

					fragment->permutations.count = 0;
					fragment->permutations.start_index = m_pass_postprocess_implementation->ps_permutations.count;
					current_permutation = NULL;

					if (argument)
					{
						current_fragment->switch_parameter_index = find_switch_parameter(argument + 1);
					}

					if (current_fragment->switch_parameter_index == NONE)
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): bad switch argument \"%s\"", m_name, line_index, argument);
						success = false;
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected switch, or bad argument", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_case:
			{
				long enum_index = argument ? atoi(argument) : NONE;

				if (current_fragment->switch_parameter_index == NONE || enum_index < 0)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected case, or bad argument", m_name, line_index);
					success = false;
					break;
				}

				match_assert(THIS_FILE, 3498, m_pass_postprocess_implementation->ps_combiners.count<(1<<k_tag_block_index_start_bits)-1);
				match_assert(THIS_FILE, 3499, m_pass_postprocess_implementation->ps_constants.count<(1<<k_tag_block_index_start_bits)-1);

				current_permutation = tag_block_index_add_element<s_pixel_shader_permutation>(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations);
				current_permutation->enum_index = (short)enum_index;
				current_permutation->combiners.start_index = m_pass_postprocess_implementation->ps_combiners.count;
				current_permutation->combiners.count = 0;
				current_permutation->constants.start_index = m_pass_postprocess_implementation->ps_constants.count;
				current_permutation->constants.count = 0;
				break;
			}
			case _pixel_shader_code_line_end_switch:
				if (current_fragment->switch_parameter_index != NONE)
				{
					long fragment_index = tag_block_add_element(&m_pass_postprocess_implementation->ps_fragments);

					match_assert(THIS_FILE, 3526, m_pass_postprocess_implementation->ps_permutations.count<(1<<k_tag_block_index_start_bits)-1);
					match_assert(THIS_FILE, 3527, m_pass_postprocess_implementation->ps_combiners.count<(1<<k_tag_block_index_start_bits)-1);
					match_assert(THIS_FILE, 3528, m_pass_postprocess_implementation->ps_constants.count<(1<<k_tag_block_index_start_bits)-1);

					fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, fragment_index, s_pixel_shader_fragment);

					current_fragment = fragment;
					fragment->switch_parameter_index = NONE;
					fragment->permutations.start_index = m_pass_postprocess_implementation->ps_permutations.count;
					fragment->permutations.count = 0;
					current_permutation = tag_block_index_add_element<s_pixel_shader_permutation>(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations);
					current_permutation->enum_index = NONE;
					current_permutation->combiners.start_index = m_pass_postprocess_implementation->ps_combiners.count;
					current_permutation->combiners.count = 0;
					current_permutation->constants.start_index = m_pass_postprocess_implementation->ps_constants.count;
					current_permutation->constants.count = 0;
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected endswitch", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_define_register_pointer:
				if (!code_started)
				{
					if (!argument || argument[0] != '$' || argument[1] == '\0' || strlen(argument + 1) >= k_maximum_parse_variable_name_length)
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): bad register-ptr string", m_name, line_index);
						success = false;
					}
					else if (register_pointer_count >= NUMBEROF(register_pointers))
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): too many register-ptrs (max= %d)", m_name, line_index, _parse_register_maximum_user_defined_count);
						success = false;
					}
					else
					{
						char const *name = argument + 1;

						for (long register_pointer_index = 0; register_pointer_index < register_pointer_count; register_pointer_index++)
						{
							if (strncmp(register_pointers[register_pointer_index].name, register_pointers[register_pointer_count].name, k_maximum_parse_variable_name_length) == 0)
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): duplicate register-ptrs with the same name \"%s\"", m_name, line_index, register_pointers[register_pointer_count].name);
								success = false;
								break;
							}
						}

						if (find_value_parameter(name) != NONE ||
							find_color_parameter(name) != NONE ||
							find_switch_parameter(name) != NONE ||
							find_bitmap_parameter(name) != NONE)
						{
							error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr name conflict with parameter name \"%s\"", m_name, line_index, name);
							success = false;
						}

						csstrnzcpy(register_pointers[register_pointer_count].name, name, k_maximum_parse_variable_name_length);
						register_pointer_count++;
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected register-ptr after start of code", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_set_register_pointer:
				if (!argument || argument[0] != '$' || argument[1] == '\0' || strlen(argument + 1) >= k_maximum_parse_variable_name_length || !remaining || strlen(remaining) >= 32)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr set string not found or too long", m_name, line_index);
					success = false;
				}
				else
				{
					char const *name = argument + 1;

					match_assert(THIS_FILE, 3644, current_fragment);
					match_assert(THIS_FILE, 3645, current_permutation);

					for (long register_pointer_index = 0; register_pointer_index < register_pointer_count; register_pointer_index++)
					{
						if (strncmp(register_pointers[register_pointer_index].name, name, k_maximum_parse_variable_name_length) == 0)
						{
							break;
						}
					}

					/* register pointers were never finished: every use of one ends here */
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr \"%s\" has not been defined", m_name, line_index, argument);
					success = false;
				}
				continue;
			case _pixel_shader_code_line_force_fragmented:
				force_fragmented = true;
				break;
			case _pixel_shader_code_line_comment:
				break;
			case _pixel_shader_code_line_end:
				if (!current_fragment || current_fragment->switch_parameter_index != NONE)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected end of code (missing endswitch?)", m_name, line_index);
					success = false;
				}

				finished = true;
				break;
			default:
				error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unknown line type (maybe an unsupported compiler directive?)", m_name, line_index);
				success = false;
				break;
			}

			if (finished)
			{
				break;
			}
		}

		if (success)
		{
			if (force_fragmented ||
				m_pass_postprocess_implementation->ps_fragments.count != 1 ||
				current_fragment->switch_parameter_index != NONE ||
				current_fragment->permutations.count != 1 ||
				!current_permutation ||
				current_permutation->enum_index != NONE)
			{
				long fragment_index;
				long permutation_index;
				long remapped_fragment_count = 0;
				long remapped_fragment_indices[k_maximum_pixel_shader_fragments];

				csmemset(remapped_fragment_indices, NONE, sizeof(remapped_fragment_indices));

				for (fragment_index = m_pass_postprocess_implementation->ps_fragments.count - 1; success && fragment_index >= 0; fragment_index--)
				{
					current_fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, fragment_index, s_pixel_shader_fragment);

					if (current_fragment->permutations.count != 1 ||
						TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations.start_index, s_pixel_shader_permutation)->enum_index != NONE)
					{
						long maximum_enum_index = NONE;
						unsigned long enum_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_pixel_shader_enum_values)];

						csmemset(enum_bitvector, 0, sizeof(enum_bitvector));

						for (permutation_index = 0; permutation_index < current_fragment->permutations.count; permutation_index++)
						{
							current_permutation = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_permutations, permutation_index + current_fragment->permutations.start_index, s_pixel_shader_permutation);

							match_assert(THIS_FILE, 3868, current_permutation->enum_index>=0 && current_permutation->enum_index<sizeof(enum_bitvector)*8);

							maximum_enum_index = MAX(current_permutation->enum_index, maximum_enum_index);

							if (BIT_VECTOR_TEST_FLAG(enum_bitvector, current_permutation->enum_index))
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: duplicate case #%d in fragment #%d", m_name, current_permutation->enum_index, fragment_index);
								success = false;
								break;
							}

							BIT_VECTOR_SET_FLAG(enum_bitvector, current_permutation->enum_index, true);
						}

						if (!success)
						{
							break;
						}

						if (maximum_enum_index != NONE)
						{
							for (long enum_index = 0; enum_index < maximum_enum_index; enum_index++)
							{
								if (!BIT_VECTOR_TEST_FLAG(enum_bitvector, enum_index))
								{
									tag_block_insert_element(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations.start_index);
									current_fragment->permutations.count++;
									current_permutation = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_permutations, current_fragment->permutations.start_index, s_pixel_shader_permutation);
									current_permutation->combiners.count = 0;
									current_permutation->constants.count = 0;
									current_permutation->enum_index = (short)enum_index;

									for (long later_fragment_index = fragment_index + 1; later_fragment_index < m_pass_postprocess_implementation->ps_fragments.count; later_fragment_index++)
									{
										s_pixel_shader_fragment *fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, later_fragment_index, s_pixel_shader_fragment);

										fragment->permutations.start_index++;
									}
								}
							}

							qsort_elements((s_pixel_shader_permutation *)m_pass_postprocess_implementation->ps_permutations.address + current_fragment->permutations.start_index, current_fragment->permutations.count, sizeof(s_pixel_shader_permutation), (sort_elements_compare_function)pixel_shader_permutation_compare, NULL);
						}
					}

					remapped_fragment_indices[fragment_index] = remapped_fragment_count++;
				}

				for (fragment_index = 0; fragment_index < m_pass_postprocess_implementation->ps_fragments.count - 1; fragment_index++)
				{
					current_fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_fragments, fragment_index, s_pixel_shader_fragment);

					for (permutation_index = 0; permutation_index < current_fragment->permutations.count; permutation_index++)
					{
						if (TEST_FLAG(TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_permutations, permutation_index + current_fragment->permutations.start_index, s_pixel_shader_permutation)->flags, _pixel_shader_permutation_has_final_combiner_bit))
						{
							error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: final combiner present in ps fragment #%d", m_name, fragment_index);
							success = false;
							goto done;
						}
					}
				}
			}
			else
			{
				XBOX_D3DPixelShaderDef *result = (XBOX_D3DPixelShaderDef *)m_pass_postprocess_implementation->pixel_shader;

				result->PSCombinerCount = PS_COMBINERCOUNT(
					current_permutation->combiners.count - TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit),
					PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				m_pass_postprocess_implementation->value_parameter_flags = current_permutation->value_parameter_flags;
				m_pass_postprocess_implementation->color_parameter_flags = current_permutation->color_parameter_flags;

				for (long combiner_index = 0; combiner_index < current_permutation->combiners.count; combiner_index++)
				{
					s_pixel_shader_combiner const *combiner = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_implementation->ps_combiners, combiner_index + current_permutation->combiners.start_index, s_pixel_shader_combiner);

					if (combiner_index >= current_permutation->combiners.count - 1 && TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit))
					{
						result->PSFinalCombinerInputsABCD = combiner->rgb_inputs;
						result->PSFinalCombinerInputsEFG = combiner->alpha_inputs;
						result->PSFinalCombinerConstant0 = combiner->constant0;
						result->PSFinalCombinerConstant1 = combiner->constant1;
					}
					else
					{
						result->PSRGBInputs[combiner_index] = combiner->rgb_inputs;
						result->PSRGBOutputs[combiner_index] = combiner->rgb_outputs;
						result->PSAlphaInputs[combiner_index] = combiner->alpha_inputs;
						result->PSAlphaOutputs[combiner_index] = combiner->alpha_outputs;
						result->PSConstant0[combiner_index] = combiner->constant0;
						result->PSConstant1[combiner_index] = combiner->constant1;
					}
				}

				if (!TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit))
				{
					result->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(0, 0, 0, PS_REGISTER_R0);
					result->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(0, 0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
				}

				tag_block_delete_all_elements(&m_pass_postprocess_implementation->ps_fragments);

				if (register_pointer_count > 0)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: register-ptrs are not valid for non-fragmented pixel shader", m_name);
					success = false;
				}
			}
		}
	}

done:
	return success;
}

bool c_shader_postprocess_builder::build_default_render_states(s_shader_gpu_state *gpu_state, s_shader_gpu_state_reference *constant_state, s_shader_gpu_state_reference *volatile_state, s_shader_gpu_state_reference *default_state) const
{
	s_shader_gpu_state_reference *states[] = { constant_state, volatile_state, default_state };

	match_assert(THIS_FILE, 3987, gpu_state!=NULL);
	match_assert(THIS_FILE, 3988, constant_state!=NULL);
	match_assert(THIS_FILE, 3989, volatile_state!=NULL);
	match_assert(THIS_FILE, 3990, default_state!=NULL);

	csmemset(default_state, 0, sizeof(*default_state));
	default_state->render_states.start_index = gpu_state->render_states.count;

	for (long state_index = 0; state_index < 2; state_index++)
	{
		s_tag_block_index *render_states = &states[state_index]->render_states;
		long render_state_index = 0;

		while (render_state_index < render_states->count)
		{
			s_render_state const *render_state = TAG_BLOCK_GET_ELEMENT(&gpu_state->render_states, render_state_index, s_render_state);
			s_render_state const *default_render_state = get_default_render_state(render_state->state_index);

			if (default_render_state)
			{
				if (default_render_state->value == render_state->value)
				{
					tag_block_delete_element(&gpu_state->render_states, render_states->start_index + render_state_index);
					render_states->count--;

					for (long other_state_index = 0; other_state_index < NUMBEROF(states); other_state_index++)
					{
						if (states[other_state_index]->render_states.start_index > render_states->start_index)
						{
							states[other_state_index]->render_states.start_index--;
						}
					}
				}
				else
				{
					*tag_block_index_add_element<s_render_state>(&gpu_state->render_states, default_state->render_states) = *default_render_state;
					render_state_index++;
				}
			}
			else
			{
				render_state_index++;
			}
		}
	}

	return true;
}

real c_shader_postprocess_builder::get_value(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *value_parameter) const
{
	real value;

	match_assert(THIS_FILE, 4050, value_parameter!=NULL);
	match_assert(THIS_FILE, 4051, value_parameter->type==_shader_parameter_type_value);

	if (shader_parameter && template_parameter)
	{
		value = shader_parameter->value;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property->type == _shader_animation_type_value)
				{
					match_assert(THIS_FILE, 4063, animation_property->function.is_constant());

					value = animation_property->function.evaluate(0.0f, 0.0f);
					value = animation_property->function.map_to_output_range(value);
					break;
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		value = template_parameter->default_value;
	}
	else
	{
		value = value_parameter->default_value;
	}

	return value;
}

void c_shader_postprocess_builder::get_color(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *color_parameter, real_rgb_color *color) const
{
	match_assert(THIS_FILE, 4090, color!=NULL);
	match_assert(THIS_FILE, 4091, color_parameter!=NULL);
	match_assert(THIS_FILE, 4092, color_parameter->type==_shader_parameter_type_color);

	if (shader_parameter && template_parameter)
	{
		*color = shader_parameter->color;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property->type == _shader_animation_type_color)
				{
					real input;

					match_assert(THIS_FILE, 4106, animation_property->function.is_constant());

					input = animation_property->function.evaluate(0.0f, 0.0f);
					animation_property->function.evaluate_color(input, color);
					break;
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		*color = template_parameter->default_color;
	}
	else
	{
		*color = color_parameter->default_color;
	}
}

long c_shader_postprocess_builder::get_bitmap(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter, s_shader_pass_parameter const *bitmap_parameter) const
{
	long bitmap_group_index = NONE;

	match_assert(THIS_FILE, 4131, bitmap_parameter!=NULL);
	match_assert(THIS_FILE, 4132, bitmap_parameter->type==_shader_parameter_type_bitmap);

	if (shader_parameter && template_parameter)
	{
		bitmap_group_index = shader_parameter->bitmap.index;
	}

	if (bitmap_group_index == NONE && template_parameter)
	{
		bitmap_group_index = template_parameter->default_bitmap.index;
	}

	if (bitmap_group_index == NONE)
	{
		bitmap_group_index = bitmap_parameter->default_bitmap.index;
	}

	return bitmap_group_index;
}

bool c_shader_postprocess_builder::animation_property_allowed(long animation_property_type, s_shader_template_parameter const *shader_template_parameter) const
{
	static word animation_property_flags[k_number_of_shader_animation_property_types] =
	{
		FLAG(_shader_template_bitmap_animation_scale_uniform_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_rotation_bit),
		0,
		0,
		0,
		0,
		0,
		FLAG(_shader_template_bitmap_animation_index_bit)
	};
	bool allowed = true;

	match_assert(THIS_FILE, 4175, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);
	match_assert(THIS_FILE, 4176, shader_template_parameter!=NULL);

	switch (shader_template_parameter->type)
	{
	case _shader_parameter_type_bitmap:
		allowed = TEST_MASK(shader_template_parameter->bitmap_animation_flags, animation_property_flags[animation_property_type]);
		break;
	case _shader_parameter_type_value:
	case _shader_parameter_type_color:
		allowed = true;
		break;
	default:
		match_unreachable(THIS_FILE, 4190);
	}

	return allowed;
}

long c_shader_postprocess_builder::get_bitmap_transform_type(long animation_property_type) const
{
	static long bitmap_transform_types[k_number_of_shader_animation_property_types] =
	{
		_shader_bitmap_transform_type_scale_x,
		_shader_bitmap_transform_type_scale_x,
		_shader_bitmap_transform_type_scale_y,
		_shader_bitmap_transform_type_scale_z,
		_shader_bitmap_transform_type_translation_x,
		_shader_bitmap_transform_type_translation_y,
		_shader_bitmap_transform_type_translation_z,
		_shader_bitmap_transform_type_rotation_angle,
		_shader_bitmap_transform_type_rotation_angle,
		_shader_bitmap_transform_type_rotation_axis_x,
		_shader_bitmap_transform_type_rotation_axis_y,
		NONE,
		NONE,
		_shader_bitmap_transform_type_bitmap_index
	};

	match_assert(THIS_FILE, 4217, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);

	return bitmap_transform_types[animation_property_type];
}

real c_shader_postprocess_builder::get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const
{
	real value = 0.0f;

	if (TEST_MASK(FLAG(bitmap_transform_type), FLAG_RANGE(_shader_bitmap_transform_type_bitmap_index, _shader_bitmap_transform_type_scale_z)))
	{
		if (template_parameter)
		{
			value = template_parameter->bitmap_scale;

			if (fabs(value) < k_real_epsilon)
			{
				value = 1.0f;
			}
		}
		else
		{
			value = 1.0f;
		}
	}

	return value;
}

bool c_shader_postprocess_builder::bitmap_is_dynamic(long texture_index) const
{
	bool result = false;

	if (m_bitmap_parameters.count > texture_index)
	{
		s_shader_pass_parameter const *bitmap_parameter = m_bitmap_parameters.get_element(texture_index);
		s_shader_parameter const *shader_parameter = get_shader_parameter(bitmap_parameter->name, bitmap_parameter->type);
		s_shader_template_parameter const *template_parameter = get_template_parameter(bitmap_parameter->name, bitmap_parameter->type);

		if (shader_parameter && template_parameter && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property_allowed(animation_property->type, template_parameter) &&
					get_bitmap_transform_type(animation_property->type) == _shader_bitmap_transform_type_bitmap_index &&
					!animation_property->function.is_constant())
				{
					result = true;
				}
			}
		}
	}

	return result;
}

bool c_shader_postprocess_builder::parameter_is_dynamic(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter) const
{
	bool result = false;

	if (template_parameter && shader_parameter)
	{
		if (template_parameter->type != _shader_parameter_type_bitmap)
		{
			if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit) && shader_parameter->animation_properties.count > 0)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, 0, s_shader_animation_property);

				result = !animation_property->function.is_constant();
			}
		}
		else
		{
			if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
			{
				for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
				{
					s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

					if (animation_property_allowed(animation_property->type, template_parameter) &&
						animation_property->type != _shader_animation_type_bitmap_index &&
						!animation_property->function.is_constant())
					{
						result = true;
						break;
					}
				}
			}
		}
	}

	return result;
}

void c_shader_postprocess_builder::add_render_state(byte state_index, unsigned long value)
{
	s_render_state *render_state = tag_block_index_add_element<s_render_state>(&m_gpu_state->render_states, m_gpu_state_reference->render_states);

	if (render_state)
	{
		render_state->state_index = state_index;
		render_state->value = value;
	}
}

void c_shader_postprocess_builder::add_texture_stage_state(word stage_index, byte state_index, unsigned long value)
{
	s_texture_stage_state *texture_stage_state;

	match_assert(THIS_FILE, 4319, stage_index<4);

	texture_stage_state = tag_block_index_add_element<s_texture_stage_state>(&m_gpu_state->texture_stage_states, m_gpu_state_reference->texture_stage_states);

	if (texture_stage_state)
	{
		texture_stage_state->stage_index = (byte)stage_index;
		texture_stage_state->state_index = state_index;
		texture_stage_state->value = value;
	}
}

void c_shader_postprocess_builder::add_render_state_parameter(word constant, string_id parameter_name)
{
	static long parameter_types[k_number_of_shader_state_constants] =
	{
		_shader_parameter_type_color,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_color
	};

	if (constant < k_number_of_shader_state_constants)
	{
		long parameter_type = parameter_types[constant];
		long parameter_index;

		if (parameter_type == _shader_parameter_type_value)
		{
			parameter_index = find_value_parameter(parameter_name);
		}
		else
		{
			parameter_index = find_color_parameter(parameter_name);
		}

		if (parameter_index != NONE)
		{
			s_render_state_parameter *parameter = tag_block_index_add_element<s_render_state_parameter>(&m_gpu_state->render_state_parameters, m_gpu_state_reference->render_state_parameters);

			if (parameter)
			{
				parameter->parameter_index = (char)parameter_index;
				parameter->parameter_type = (byte)parameter_type;
				parameter->state_index = (byte)constant;
			}
			else
			{
				error(_error_silent, "ERROR: failed to add render state parameter");
			}
		}
		else
		{
			error(_error_silent, "ERROR: parameter '%s' doesn't exist in tag '%s'", string_id_get_string_const(parameter_name), m_name);
		}
	}
}

void c_shader_postprocess_builder::add_texture_stage_state_parameter(byte stage_index, word constant, string_id parameter_name)
{
	static long parameter_types[k_number_of_shader_texture_state_constants] =
	{
		_shader_parameter_type_value,
		_shader_parameter_type_color,
		_shader_parameter_type_color,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value,
		_shader_parameter_type_value
	};

	if (constant < k_number_of_shader_texture_state_constants)
	{
		long parameter_type = parameter_types[constant];
		long parameter_index;

		if (parameter_type == _shader_parameter_type_value)
		{
			parameter_index = find_value_parameter(parameter_name);
		}
		else
		{
			parameter_index = find_color_parameter(parameter_name);
		}

		if (parameter_index != NONE)
		{
			s_texture_stage_state_parameter *parameter = tag_block_index_add_element<s_texture_stage_state_parameter>(&m_gpu_state->texture_stage_state_parameters, m_gpu_state_reference->texture_stage_state_parameters);

			if (parameter)
			{
				parameter->stage_index = stage_index;
				parameter->parameter_index = (char)parameter_index;
				parameter->parameter_type = (byte)parameter_type;
				parameter->state_index = (byte)constant;
			}
			else
			{
				error(_error_silent, "ERROR: failed to add texture stage state parameter");
			}
		}
		else
		{
			error(_error_silent, "ERROR: parameter '%s' doesn't exist in tag '%s'", string_id_get_string_const(parameter_name), m_name);
		}
	}
}

void c_shader_postprocess_builder::add_texture(word stage_index, char parameter_index, short extern_index)
{
	s_texture *texture;

	match_assert(THIS_FILE, 4390, stage_index<4);

	texture = tag_block_index_add_element<s_texture>(&m_gpu_state->textures, m_gpu_state_reference->textures);

	if (texture)
	{
		texture->stage_index = (byte)stage_index;
		texture->parameter_index = parameter_index;
		texture->extern_index = (byte)extern_index;
		texture->flags = 0;

		if (extern_index != _shader_texture_extern_none && m_pass_postprocess_implementation)
		{
			BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_texture_externs, extern_index, true);
		}
	}
}

void c_shader_postprocess_builder::add_vn_constant(word register_index, short parameter_index, word component_mask, short scale_by_texture_stage)
{
	s_vertex_shader_constant *constant = tag_block_index_add_element<s_vertex_shader_constant>(&m_gpu_state->vn_constants, m_gpu_state_reference->vn_constants);

	if (constant)
	{
		constant->register_index = (byte)register_index;
		constant->parameter_index = (char)parameter_index;
		constant->component_mask = (byte)component_mask;
		constant->scale_by_texture_stage = (char)scale_by_texture_stage;
	}
}

void c_shader_postprocess_builder::add_cn_constant(word register_index, short parameter_index, word component_mask, short scale_by_texture_stage)
{
	s_vertex_shader_constant *constant = tag_block_index_add_element<s_vertex_shader_constant>(&m_gpu_state->cn_constants, m_gpu_state_reference->cn_constants);

	if (constant)
	{
		constant->register_index = (byte)register_index;
		constant->parameter_index = (char)parameter_index;
		constant->component_mask = (byte)component_mask;
		constant->scale_by_texture_stage = (char)scale_by_texture_stage;
	}
}

void c_shader_postprocess_builder::add_bitmap_transform(char parameter_index, byte bitmap_transform_index, real value)
{
	s_shader_postprocess_bitmap_transform *bitmap_transform = tag_block_index_add_element<s_shader_postprocess_bitmap_transform>(&m_level_of_detail->bitmap_transforms, m_shader_implementation->bitmap_transforms);

	if (bitmap_transform)
	{
		bitmap_transform->parameter_index = parameter_index;
		bitmap_transform->bitmap_transform_index = bitmap_transform_index;
		bitmap_transform->value = value;
	}
}

void c_shader_postprocess_builder::build_extern_list(array_template<s_shader_pass_parameter> const *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const
{
	match_assert(THIS_FILE, 4459, output_list!=NULL);
	match_assert(THIS_FILE, 4460, required_externs!=NULL);

	tag_block_resize(output_list, 0);
	*required_externs = 0;

	for (long parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		s_shader_pass_parameter const *parameter = parameters->get_element(parameter_index);

		if (parameter->source_extern != 0 && get_extern_type(parameter->source_extern) == extern_type)
		{
			word extern_index = get_remapped_extern_index(parameter->source_extern);
			long reference_index = tag_block_add_element(output_list);

			if (reference_index != NONE)
			{
				s_extern_reference *reference = TAG_BLOCK_GET_ELEMENT(output_list, reference_index, s_extern_reference);

				BIT_VECTOR_SET_FLAG(required_externs, extern_index, true);
				reference->extern_index = (char)extern_index;
				reference->parameter_index = (char)parameter_index;
			}
		}
	}
}

s_shader_pass_parameter *c_shader_postprocess_builder::get_value_parameter(string_id name)
{
	short parameter_index = find_value_parameter(name);

	return parameter_index != NONE ? m_value_parameters.get_element(parameter_index) : NULL;
}

s_shader_pass_parameter *c_shader_postprocess_builder::get_color_parameter(string_id name)
{
	short parameter_index = find_color_parameter(name);

	return parameter_index != NONE ? m_color_parameters.get_element(parameter_index) : NULL;
}

s_shader_pass_parameter *c_shader_postprocess_builder::get_switch_parameter(string_id name)
{
	short parameter_index = find_switch_parameter(name);

	return parameter_index != NONE ? m_switch_parameters.get_element(parameter_index) : NULL;
}

s_shader_pass_parameter *c_shader_postprocess_builder::get_bitmap_parameter(string_id name)
{
	short parameter_index = find_bitmap_parameter(name);

	return parameter_index != NONE ? m_bitmap_parameters.get_element(parameter_index) : NULL;
}

short c_shader_postprocess_builder::find_parameter(array_template<s_shader_pass_parameter> const *parameters, string_id name) const
{
	for (short parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		if (parameters->get_element(parameter_index)->name == name)
		{
			return parameter_index;
		}
	}

	return NONE;
}

short c_shader_postprocess_builder::find_value_parameter(string_id name) const
{
	return find_parameter(&m_value_parameters, name);
}

short c_shader_postprocess_builder::find_color_parameter(string_id name) const
{
	return find_parameter(&m_color_parameters, name);
}

short c_shader_postprocess_builder::find_switch_parameter(string_id name) const
{
	return find_parameter(&m_switch_parameters, name);
}

short c_shader_postprocess_builder::find_bitmap_parameter(string_id name) const
{
	return find_parameter(&m_bitmap_parameters, name);
}

short c_shader_postprocess_builder::find_parameter(array_template<s_shader_pass_parameter> const *parameters, char const *name) const
{
	for (short parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		if (strcmp(string_id_get_string_const(parameters->get_element(parameter_index)->name), name) == 0)
		{
			return parameter_index;
		}
	}

	return NONE;
}

short c_shader_postprocess_builder::find_value_parameter(char const *name) const
{
	return find_parameter(&m_value_parameters, name);
}

short c_shader_postprocess_builder::find_color_parameter(char const *name) const
{
	return find_parameter(&m_color_parameters, name);
}

short c_shader_postprocess_builder::find_switch_parameter(char const *name) const
{
	return find_parameter(&m_switch_parameters, name);
}

short c_shader_postprocess_builder::find_bitmap_parameter(char const *name) const
{
	return find_parameter(&m_bitmap_parameters, name);
}

s_shader_parameter const *c_shader_postprocess_builder::get_shader_parameter(string_id name) const
{
	for (long parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
	{
		if (m_shader_parameters.get_element(parameter_index)->name == name)
		{
			return m_shader_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_parameter const *c_shader_postprocess_builder::get_shader_parameter(string_id name, long type) const
{
	for (long parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
	{
		if (m_shader_parameters.get_element(parameter_index)->name == name && m_shader_parameters.get_element(parameter_index)->type == type)
		{
			return m_shader_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_template_parameter const *c_shader_postprocess_builder::get_template_parameter(string_id name) const
{
	for (long parameter_index = 0; parameter_index < m_shader_template_parameters.size(); parameter_index++)
	{
		if (m_shader_template_parameters.get_element(parameter_index)->name == name)
		{
			return m_shader_template_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_template_parameter const *c_shader_postprocess_builder::get_template_parameter(string_id name, long type) const
{
	for (long parameter_index = 0; parameter_index < m_shader_template_parameters.size(); parameter_index++)
	{
		if (m_shader_template_parameters.get_element(parameter_index)->name == name && m_shader_template_parameters.get_element(parameter_index)->type == type)
		{
			return m_shader_template_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

bool c_shader_postprocess_builder::extern_is_dynamic(word extern_index) const
{
	match_assert(THIS_FILE, 4740, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 4741, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 4742, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].dynamic == true;
}

bool c_shader_postprocess_builder::extern_depends_on_shader(word extern_index) const
{
	match_assert(THIS_FILE, 4750, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 4751, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 4752, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return TEST_FLAG(g_extern_remapping[extern_index].dependency_flags, _shader_extern_dependency_shader);
}

word c_shader_postprocess_builder::get_extern_type(word extern_index) const
{
	match_assert(THIS_FILE, 4760, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 4761, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 4762, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].parameter_type;
}

word c_shader_postprocess_builder::get_remapped_extern_index(word extern_index) const
{
	match_assert(THIS_FILE, 4770, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 4771, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 4772, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].remapped_extern_index;
}

/* ---------- c_shader_postprocess_builder_new */

c_shader_postprocess_builder_new::c_shader_postprocess_builder_new(void)
{
	m_source_implementation = NULL;
	m_pass_postprocess_definition = NULL;
	m_pass_postprocess_implementation = NULL;
	m_template_postprocess_definition = NULL;
	m_unknown7c = 0;
	m_unknown80 = 0;
	m_name = NULL;
}

c_shader_postprocess_builder_new::~c_shader_postprocess_builder_new(void)
{
}

void c_shader_postprocess_builder_new::initialize(s_shader_pass_definition *pass_definition, tag_block const *pass_parameters, tag_block const *shader_parameters, s_shader_template_definition const *shader_template)
{
	clear();
	m_source_pass_definition = pass_definition;
	add_pass_parameters(pass_parameters);
	add_template_parameters(shader_template);
	add_shader_parameters(shader_parameters);
}

bool c_shader_postprocess_builder_new::build_shader(s_shader_postprocess_definition_new *shader, s_shader_template_definition const *shader_template, char const *name)
{
	bool success = true;

	m_name = name;

	if (shader_template->postprocess_definition.count > 0)
	{
		build_constant_lists(shader_template);

		tag_block_resize(&shader->bitmaps, 0);
		for (long index = 0; index < m_bitmaps.size(); index++)
		{
			s_shader_postprocess_bitmap_new *bitmap = tag_block_add<s_shader_postprocess_bitmap_new>(&shader->bitmaps);

			evaluate_bitmap(m_bitmaps.get_element(index), bitmap);
		}

		tag_block_resize(&shader->pixel_constants, 0);
		for (long index = 0; index < m_pixel_constants.size(); index++)
		{
			real_vector4d value = { 0.0f, 0.0f, 0.0f, 0.0f };
			real_argb_color color;

			evaluate_constant(m_pixel_constants.get_element(index), &value);
			color.red = value.i;
			color.green = value.j;
			color.blue = value.k;
			color.alpha = value.l;
			color.alpha = PIN(color.alpha, 0.0f, 1.0f);
			color.red = PIN(color.red, 0.0f, 1.0f);
			color.green = PIN(color.green, 0.0f, 1.0f);
			color.blue = PIN(color.blue, 0.0f, 1.0f);
			*tag_block_add<pixel32>(&shader->pixel_constants) = real_argb_color_to_pixel32(&color);
		}

		tag_block_resize(&shader->vertex_constants, 0);
		for (long index = 0; index < m_vertex_constants.size(); index++)
		{
			real_vector4d data = { 0.0f, 0.0f, 0.0f, 0.0f };

			evaluate_constant(m_vertex_constants.get_element(index), &data);
			*tag_block_add<real_vector4d>(&shader->vertex_constants) = data;
		}

		build_shader_levels_of_detail(shader, shader_template);

		if (m_animated_parameters.size() > 0)
		{
			build_overlays(shader);

			for (long index = 0; index < shader->animated_parameter_references.count; index++)
			{
				s_shader_postprocess_animated_parameter_reference const *reference = shader->get_parameter_reference(index);

				match_vassert(THIS_FILE, 5652, reference->bitmap.parameter_index>=0 && reference->bitmap.parameter_index<shader->parameters.count, "reference->animated_parameter_index>=0 && reference->animated_parameter_index<shader->parameters.count");
			}
		}

		tag_block_resize(&shader->bitmap_properties, k_shader_bitmap_property_count);
		tag_block_resize(&shader->color_properties, k_shader_color_property_count);
		tag_block_resize(&shader->value_properties, k_shader_value_property_count);

		for (long index = 0; index < k_shader_bitmap_property_count; index++)
		{
			static long bitmap_properties[k_shader_bitmap_property_count] =
			{
				_shader_property_type_diffuse_map,
				_shader_property_type_lightmap_emissive_map,
				_shader_property_type_lightmap_alphatest_map,
				_shader_property_type_lightmap_translucent_map,
				_shader_property_type_active_camo_bump_map
			};
			string_id parameter_name = get_property_parameter_name(shader_template, bitmap_properties[index]);
			s_shader_postprocess_bitmap_property *bitmap_property = TAG_BLOCK_GET_ELEMENT(&shader->bitmap_properties, index, s_shader_postprocess_bitmap_property);

			if (parameter_name != 0)
			{
				bitmap_property->bitmap_index = (short)find_bitmap(parameter_name);
				bitmap_property->animated_parameter_index = (short)find_animated_parameter(parameter_name);
			}
			else
			{
				bitmap_property->bitmap_index = NONE;
				bitmap_property->animated_parameter_index = NONE;
			}
		}

		for (long index = 0; index < k_shader_color_property_count; index++)
		{
			static long color_properties[k_shader_color_property_count] =
			{
				_shader_property_type_lightmap_emissive_color,
				_shader_property_type_lightmap_translucent_color
			};
			string_id parameter_name = get_property_parameter_name(shader_template, color_properties[index]);
			s_shader_postprocess_color_property *color_property = TAG_BLOCK_GET_ELEMENT(&shader->color_properties, index, s_shader_postprocess_color_property);

			evaluate_color(parameter_name, &color_property->color);
		}

		for (long index = 0; index < k_shader_value_property_count; index++)
		{
			static long value_properties[k_shader_value_property_count] =
			{
				_shader_property_type_lightmap_emissive_power,
				_shader_property_type_lightmap_resolution_scale,
				_shader_property_type_lightmap_half_life,
				_shader_property_type_lightmap_diffuse_scale,
				_shader_property_type_lightmap_translucent_alpha,
				_shader_property_type_lightmap_foliage_scale
			};
			string_id parameter_name = get_property_parameter_name(shader_template, value_properties[index]);
			s_shader_postprocess_value_property *value_property = TAG_BLOCK_GET_ELEMENT(&shader->value_properties, index, s_shader_postprocess_value_property);

			value_property->value = evaluate_value(parameter_name);
		}

		clear();
	}
	else
	{
		success = false;
	}

	return success;
}

bool c_shader_postprocess_builder_new::build_template(s_shader_template_definition *shader_template, char const *name)
{
	bool success = true;

	m_name = name;
	tag_block_resize(&shader_template->postprocess_definition, 0);
	tag_block_resize(&shader_template->postprocess_definition, 1);
	m_template_postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, 0, s_shader_template_postprocess_definition_new);
	build_constant_lists(shader_template);

	for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count && success; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *source_lod = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);
		s_shader_template_postprocess_level_of_detail_new *lod = tag_block_add<s_shader_template_postprocess_level_of_detail_new>(&m_template_postprocess_definition->levels_of_detail);

		lod->available_layer_flags = 0;
		lod->projected_height_percentage = source_lod->projected_diameter * (1.0f / 480.0f);

		if (level_of_detail_index == shader_template->levels_of_detail.count - 1)
		{
			lod->projected_height_percentage = 0.0f;
		}

		tag_block_index_new(lod->layers, m_template_postprocess_definition->layers);
		tag_block_resize(&m_template_postprocess_definition->layers, m_template_postprocess_definition->layers.count + k_number_of_render_layers);
		lod->layers.count = k_number_of_render_layers;

		for (long render_layer_index = 0; render_layer_index < k_number_of_render_layers && success; render_layer_index++)
		{
			s_tag_block_index *layer = TAG_BLOCK_GET_ELEMENT(&m_template_postprocess_definition->layers, render_layer_index + lod->layers.start_index, s_tag_block_index);

			tag_block_index_new(*layer, m_template_postprocess_definition->passes);

			for (long pass_index = 0; pass_index < source_lod->passes.count && success; pass_index++)
			{
				s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&source_lod->passes, pass_index, s_shader_template_pass_reference);

				if (shader_postprocess_layer_to_render_layer(pass_reference->layer) == render_layer_index)
				{
					s_shader_template_postprocess_pass_new *pass = tag_block_index_add_element<s_shader_template_postprocess_pass_new>(&m_template_postprocess_definition->passes, *layer);
					s_shader_pass_definition const *shader_pass;

					match_assert(THIS_FILE, 5750, layer->count>=1);

					tag_reference_set(&pass->pass, pass_reference->shader_pass.group_tag, pass_reference->shader_pass.name);
					resolve_tag_reference(&pass->pass);
					tag_block_index_new(pass->implementations, m_template_postprocess_definition->implementations);

					shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass->pass.index);

					if (shader_pass->postprocess_definition.count > 0)
					{
						s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

						m_shader_pass_parameters.resize(0);
						m_bitmap_parameters.resize(0);
						add_pass_parameters(&shader_pass->parameters);

						for (long implementation_index = 0; implementation_index < pass_definition->implementations.count; implementation_index++)
						{
							s_shader_template_postprocess_implementation_new *implementation = tag_block_index_add_element<s_shader_template_postprocess_implementation_new>(&m_template_postprocess_definition->implementations, pass->implementations);
							s_shader_pass_postprocess_implementation_new const *pass_implementation = pass_definition->get_implementation(implementation_index);

							SET_FLAG(lod->available_layer_flags, render_layer_index, true);

							tag_block_index_new(implementation->bitmaps, m_template_postprocess_definition->remappings);

							for (long bitmap_parameter_index = 0; bitmap_parameter_index < m_bitmap_parameters.size(); bitmap_parameter_index++)
							{
								for (long bitmap_index = 0; bitmap_index < m_bitmaps.size(); bitmap_index++)
								{
									if (m_bitmaps.get_element(bitmap_index)->parameter_name == m_bitmap_parameters.get_element(bitmap_parameter_index)->name)
									{
										s_shader_template_postprocess_remapping_new *remapping = tag_block_index_add_element<s_shader_template_postprocess_remapping_new>(&m_template_postprocess_definition->remappings, implementation->bitmaps);

										remapping->bitmap.transform_index = (byte)bitmap_parameter_index;
										remapping->bitmap.source_index = (byte)bitmap_index;
										break;
									}
								}
							}

							tag_block_index_new(implementation->pixel_constants, m_template_postprocess_definition->remappings);

							for (long constant_info_index = 0; constant_info_index < pass_implementation->ps_constant_info.count; constant_info_index++)
							{
								s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->ps_constant_info.start_index + constant_info_index);
								long constant_index = find_pixel_constant(constant_info->parameter_name, constant_info->info.pixel_constant.component_mask, constant_info->info.pixel_constant.value_function);
								s_shader_template_postprocess_remapping_new *remapping;

								match_assert(THIS_FILE, 5796, constant_index!=NONE);

								remapping = tag_block_index_add_element<s_shader_template_postprocess_remapping_new>(&m_template_postprocess_definition->remappings, implementation->pixel_constants);
								*(s_shader_constant_info *)remapping = constant_info->info;
								remapping->pixel_constant.source_index = (byte)constant_index;
							}

							tag_block_index_new(implementation->vertex_constants, m_template_postprocess_definition->remappings);

							for (long constant_info_index = 0; constant_info_index < pass_implementation->vs_constant_info.count; constant_info_index++)
							{
								s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->vs_constant_info.start_index + constant_info_index);
								long constant_index = find_vertex_constant(constant_info->parameter_name, constant_info->info.vertex_constant.component_mask, constant_info->info.vertex_constant.texture_stage_index);
								s_shader_template_postprocess_remapping_new *remapping;

								match_assert(THIS_FILE, 5810, constant_index!=NONE);

								remapping = tag_block_index_add_element<s_shader_template_postprocess_remapping_new>(&m_template_postprocess_definition->remappings, implementation->vertex_constants);
								*(word *)remapping = *(word const *)&constant_info->info;
								remapping->vertex_constant.source_index = (byte)constant_index;
							}
						}
					}
					else
					{
						success = false;
					}
				}
			}
		}
	}

	for (long level_of_detail_index = 0; level_of_detail_index < m_template_postprocess_definition->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_postprocess_level_of_detail_new const *lod = m_template_postprocess_definition->get_level_of_detail(level_of_detail_index);

		for (long render_layer_index = 0; render_layer_index < k_number_of_render_layers; render_layer_index++)
		{
			if (render_layer_index < lod->layers.count)
			{
				s_tag_block_index const *layers = m_template_postprocess_definition->get_layer(lod->layers.start_index + render_layer_index);

				if (TEST_BIT(lod->available_layer_flags, render_layer_index))
				{
					match_assert(THIS_FILE, 5841, layers->count>0);
				}
				else
				{
					match_assert(THIS_FILE, 5845, layers->count==0);
				}
			}
			else
			{
				match_assert(THIS_FILE, 5850, !TEST_BIT(lod->available_layer_flags, render_layer_index));
			}
		}
	}

	clear();

	return success;
}

bool c_shader_postprocess_builder_new::build_pass(char const *name)
{
	bool success = true;

	m_name = name;

	match_assert(THIS_FILE, 5868, m_source_pass_definition!=NULL);

	tag_block_resize(&m_source_pass_definition->postprocess_definition, 0);
	tag_block_resize(&m_source_pass_definition->postprocess_definition, 1);
	m_pass_postprocess_definition = TAG_BLOCK_GET_ELEMENT(&m_source_pass_definition->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

	for (m_implementation_index = 0; m_implementation_index < m_source_pass_definition->implementations.count; m_implementation_index++)
	{
		m_source_implementation = TAG_BLOCK_GET_ELEMENT(&m_source_pass_definition->implementations, m_implementation_index, s_shader_pass_implementation);
		m_pass_postprocess_implementation = tag_block_add<s_shader_pass_postprocess_implementation_new>(&m_pass_postprocess_definition->implementations);
		initialize_pass_implementation(m_pass_postprocess_implementation);

		tag_reference_set(&m_pass_postprocess_implementation->vertex_shader, m_source_implementation->vertex_shader.group_tag, m_source_implementation->vertex_shader.name);
		resolve_tag_reference(&m_pass_postprocess_implementation->vertex_shader);

		success = build_render_states();
		success &= build_texture_states();
		success &= build_textures();
		success &= build_pixel_shader();
		success &= build_vertex_shader_constants();
		success &= build_default_render_states();
	}

	clear();

	return success;
}

void c_shader_postprocess_builder_new::clear(void)
{
	m_shader_parameters.clear();
	m_shader_template_parameters.clear();
	m_shader_pass_parameters.clear();
	m_bitmap_parameters.clear();
	m_pixel_constants.clear();
	m_vertex_constants.clear();
	m_bitmaps.clear();
}

void c_shader_postprocess_builder_new::add_pass_parameters(tag_block const *pass_parameters)
{
	match_assert(THIS_FILE, 5952, m_shader_pass_parameters.size()==0);
	match_assert(THIS_FILE, 5953, m_bitmap_parameters.size()==0);

	if (pass_parameters)
	{
		m_shader_pass_parameters.resize(0);
		m_bitmap_parameters.resize(0);

		for (long parameter_index = 0; parameter_index < pass_parameters->count; parameter_index++)
		{
			s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(pass_parameters, parameter_index, s_shader_pass_parameter);

			m_shader_pass_parameters.add_element(parameter);

			if (parameter->type == _shader_parameter_type_bitmap)
			{
				m_bitmap_parameters.add_element(parameter);
			}
		}
	}
}

void c_shader_postprocess_builder_new::add_shader_parameters(tag_block const *shader_parameters)
{
	long parameter_index;

	match_assert(THIS_FILE, 5976, m_shader_parameters.size()==0);

	if (shader_parameters)
	{
		for (parameter_index = 0; parameter_index < shader_parameters->count; parameter_index++)
		{
			m_shader_parameters.add_element(TAG_BLOCK_GET_ELEMENT(shader_parameters, parameter_index, s_shader_parameter));
		}
	}

	for (parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
	{
		s_shader_parameter const *shader_parameter = m_shader_parameters.get_element(parameter_index);
		s_shader_template_parameter const *template_parameter = get_template_parameter(shader_parameter->name, shader_parameter->type);

		if (template_parameter && TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit) && shader_parameter->animation_properties.count > 0)
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property_allowed(animation_property->type, template_parameter) && !animation_property->function.is_constant())
				{
					m_animated_parameters.add_element(&shader_parameter->name);
					break;
				}
			}
		}
	}
}

void c_shader_postprocess_builder_new::add_template_parameters(s_shader_template_definition const *shader_template)
{
	match_assert(THIS_FILE, 6031, m_shader_template_parameters.size()==0);

	if (shader_template)
	{
		for (long category_index = 0; category_index < shader_template->categories.count; category_index++)
		{
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

			for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
			{
				m_shader_template_parameters.add_element(TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter));
			}
		}

		/* parameters of the passes that the template does not list */
		for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count; level_of_detail_index++)
		{
			s_shader_template_level_of_detail const *lod = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

			for (long pass_index = 0; pass_index < lod->passes.count; pass_index++)
			{
				s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&lod->passes, pass_index, s_shader_template_pass_reference);

				if (pass_reference->shader_pass.index != NONE)
				{
					s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);

					for (long parameter_index = 0; parameter_index < shader_pass->parameters.count; parameter_index++)
					{
						s_shader_pass_parameter const *pass_parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);
						long template_parameter_index = find_template_parameter(pass_parameter->name);

						if (pass_parameter->source_extern == 0)
						{
							if (template_parameter_index == NONE)
							{
								s_shader_template_parameter new_parameter;

								new_parameter.name = pass_parameter->name;
								new_parameter.default_bitmap.name = NULL;
								create_tag_reference(&new_parameter.default_bitmap);
								tag_reference_copy(&pass_parameter->default_bitmap, &new_parameter.default_bitmap);
								new_parameter.type = pass_parameter->type;
								new_parameter.flags = 0;
								new_parameter.default_color = pass_parameter->default_color;
								new_parameter.default_value = pass_parameter->default_value;
								new_parameter.bitmap_type = 0;
								new_parameter.bitmap_scale = 1.0f;
								new_parameter.bitmap_animation_flags = 0;
								m_shader_template_parameters.add_element(&new_parameter);
							}
							else
							{
								s_shader_template_parameter *template_parameter = m_shader_template_parameters.get_element(template_parameter_index);

								if (template_parameter->type == _shader_parameter_type_bitmap && template_parameter->default_bitmap.index == NONE)
								{
									tag_reference_copy(&pass_parameter->default_bitmap, &template_parameter->default_bitmap);
								}
							}
						}
					}
				}
			}
		}
	}
}

void c_shader_postprocess_builder_new::build_constant_lists(s_shader_template_definition const *shader_template)
{
	m_pixel_constants.resize(0);
	m_vertex_constants.resize(0);
	m_bitmaps.resize(0);

	for (long template_parameter_index = 0; template_parameter_index < m_shader_template_parameters.size(); template_parameter_index++)
	{
		if (m_shader_template_parameters.get_element(template_parameter_index)->type == _shader_parameter_type_bitmap)
		{
			s_shader_postprocess_bitmap_parameter bitmap;

			bitmap.bitmap_group_index = m_shader_template_parameters.get_element(template_parameter_index)->default_bitmap.index;
			bitmap.parameter_name = m_shader_template_parameters.get_element(template_parameter_index)->name;
			m_bitmaps.add_element(&bitmap);
		}
	}

	for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *lod = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);

		for (long pass_index = 0; pass_index < lod->passes.count; pass_index++)
		{
			s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&lod->passes, pass_index, s_shader_template_pass_reference);
			s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);
			s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

			for (long implementation_index = 0; implementation_index < pass_definition->implementations.count; implementation_index++)
			{
				s_shader_pass_postprocess_implementation_new const *implementation = pass_definition->get_implementation(implementation_index);
				long constant_index;

				for (constant_index = 0; constant_index < implementation->ps_constants.count; constant_index++)
				{
					s_shader_pass_postprocess_constant_new const *constant = pass_definition->get_constant(implementation->ps_constants.start_index + constant_index);

					if (find_pixel_constant(constant->parameter_name, constant->component_mask, constant->function_index) == NONE)
					{
						m_pixel_constants.add_element(constant);
					}
				}

				for (constant_index = 0; constant_index < implementation->vs_constants.count; constant_index++)
				{
					s_shader_pass_postprocess_constant_new const *constant = pass_definition->get_constant(implementation->vs_constants.start_index + constant_index);

					if (find_vertex_constant(constant->parameter_name, constant->component_mask, constant->scale_by_texture_stage) == NONE)
					{
						m_vertex_constants.add_element(constant);
					}
				}
			}

			for (long parameter_index = 0; parameter_index < shader_pass->parameters.count; parameter_index++)
			{
				s_shader_pass_parameter const *parameter = TAG_BLOCK_GET_ELEMENT(&shader_pass->parameters, parameter_index, s_shader_pass_parameter);

				if (parameter->type == _shader_parameter_type_bitmap && parameter->source_extern == 0)
				{
					bool found = false;

					for (long bitmap_index = 0; bitmap_index < m_bitmaps.size() && !found; bitmap_index++)
					{
						found = m_bitmaps.get_element(bitmap_index)->parameter_name == parameter->name;
					}

					if (!found)
					{
						s_shader_postprocess_bitmap_parameter bitmap;

						bitmap.parameter_name = parameter->name;
						bitmap.bitmap_group_index = parameter->default_bitmap.index;
						m_bitmaps.add_element(&bitmap);
					}
				}
			}
		}
	}
}

void c_shader_postprocess_builder_new::build_shader_levels_of_detail(s_shader_postprocess_definition_new *shader, s_shader_template_definition const *shader_template)
{
	for (long level_of_detail_index = 0; level_of_detail_index < shader_template->levels_of_detail.count; level_of_detail_index++)
	{
		s_shader_template_level_of_detail const *source_lod = TAG_BLOCK_GET_ELEMENT(&shader_template->levels_of_detail, level_of_detail_index, s_shader_template_level_of_detail);
		s_shader_postprocess_level_of_detail_new *lod = tag_block_add<s_shader_postprocess_level_of_detail_new>(&shader->levels_of_detail);

		tag_block_index_new(lod->layers, shader->layers);
		lod->available_layer_flags = 0;

		for (long render_layer_index = 0; render_layer_index < k_number_of_render_layers; render_layer_index++)
		{
			s_tag_block_index *layer = tag_block_index_add_element<s_tag_block_index>(&shader->layers, lod->layers);

			long pass_index = 0;

			tag_block_index_new(*layer, shader->passes);

			for (long pass_reference_index = 0; pass_reference_index < source_lod->passes.count; pass_reference_index++)
			{
				s_shader_template_pass_reference const *pass_reference = TAG_BLOCK_GET_ELEMENT(&source_lod->passes, pass_reference_index, s_shader_template_pass_reference);

				if (shader_postprocess_layer_to_render_layer(pass_reference->layer) == render_layer_index)
				{
					s_shader_pass_definition const *shader_pass = (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_reference->shader_pass.index);
					s_shader_pass_postprocess_definition_new const *pass_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);
					s_tag_block_index *pass = tag_block_index_add_element<s_tag_block_index>(&shader->passes, *layer);

					tag_block_index_new(*pass, shader->implementations);
					m_shader_pass_parameters.resize(0);
					m_bitmap_parameters.resize(0);
					add_pass_parameters(&shader_pass->parameters);

					for (long implementation_index = 0; implementation_index < pass_definition->implementations.count; implementation_index++)
					{
						s_shader_pass_postprocess_implementation_new const *pass_implementation = pass_definition->get_implementation(implementation_index);
						s_shader_postprocess_implementation_new *implementation = tag_block_index_add_element<s_shader_postprocess_implementation_new>(&shader->implementations, *pass);

						tag_block_index_new(implementation->render_states, shader->animated_parameter_references);
						tag_block_index_new(implementation->texture_states, shader->animated_parameter_references);
						tag_block_index_new(implementation->pixel_constants, shader->animated_parameter_references);

						for (long index = 0; index < pass_implementation->ps_constant_info.count; index++)
						{
							s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->ps_constant_info.start_index + index);
							long parameter_index = find_animated_parameter(constant_info->parameter_name);

							if (parameter_index != NONE)
							{
								s_shader_postprocess_animated_parameter_reference *reference = tag_block_index_add_element<s_shader_postprocess_animated_parameter_reference>(&shader->animated_parameter_references, implementation->pixel_constants);
								*(s_shader_constant_info *)reference = constant_info->info;
								reference->pixel_constant.parameter_index = (byte)parameter_index;
								SET_FLAG(lod->available_layer_flags, render_layer_index, true);
							}
						}

						tag_block_index_new(implementation->vertex_constants, shader->animated_parameter_references);

						for (long index = 0; index < pass_implementation->vs_constant_info.count; index++)
						{
							s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->vs_constant_info.start_index + index);
							long parameter_index = find_animated_parameter(constant_info->parameter_name);

							if (parameter_index != NONE)
							{
								s_shader_postprocess_animated_parameter_reference *reference = tag_block_index_add_element<s_shader_postprocess_animated_parameter_reference>(&shader->animated_parameter_references, implementation->vertex_constants);
								*(word *)reference = *(word const *)&constant_info->info;
								reference->vertex_constant.parameter_index = (byte)parameter_index;
								SET_FLAG(lod->available_layer_flags, render_layer_index, true);
							}
						}

						tag_block_index_new(implementation->render_states, shader->animated_parameter_references);

						for (long index = 0; index < pass_implementation->render_state_info.count; index++)
						{
							s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->render_state_info.start_index + index);
							long parameter_index = find_or_add_animated_parameter(constant_info->parameter_name);

							if (parameter_index != NONE)
							{
								s_shader_postprocess_animated_parameter_reference *reference = tag_block_index_add_element<s_shader_postprocess_animated_parameter_reference>(&shader->animated_parameter_references, implementation->render_states);
								*(s_shader_constant_info *)reference = constant_info->info;
								reference->render_state.parameter_index = (byte)parameter_index;
								SET_FLAG(lod->available_layer_flags, render_layer_index, true);
							}
						}

						tag_block_index_new(implementation->texture_states, shader->animated_parameter_references);

						for (long index = 0; index < pass_implementation->texture_state_info.count; index++)
						{
							s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->texture_state_info.start_index + index);
							long parameter_index = find_or_add_animated_parameter(constant_info->parameter_name);

							if (parameter_index != NONE)
							{
								s_shader_postprocess_animated_parameter_reference *reference = tag_block_index_add_element<s_shader_postprocess_animated_parameter_reference>(&shader->animated_parameter_references, implementation->texture_states);
								*(s_shader_constant_info *)reference = constant_info->info;
								reference->texture_state.parameter_index = (byte)parameter_index;
								SET_FLAG(lod->available_layer_flags, render_layer_index, true);
							}
						}

						tag_block_index_new(implementation->bitmap_transforms, shader->animated_parameter_references);

						for (long index = 0; index < m_bitmap_parameters.size(); index++)
						{
							long parameter_index = find_animated_parameter(m_bitmap_parameters.get_element(index)->name);

							if (parameter_index != NONE)
							{
								s_shader_postprocess_animated_parameter_reference *reference = tag_block_index_add_element<s_shader_postprocess_animated_parameter_reference>(&shader->animated_parameter_references, implementation->bitmap_transforms);
								reference->bitmap.parameter_index = (byte)parameter_index;
								reference->bitmap.transform_index = (byte)index;
								SET_FLAG(lod->available_layer_flags, render_layer_index, true);
							}
						}
					}

					pass_index++;
				}
			}
		}
	}
}

void c_shader_postprocess_builder_new::build_overlays(s_shader_postprocess_definition_new *shader)
{
	for (long animated_parameter_index = 0; animated_parameter_index < m_animated_parameters.size(); animated_parameter_index++)
	{
		s_shader_parameter const *shader_parameter = get_shader_parameter(*m_animated_parameters.get_element(animated_parameter_index));
		s_shader_template_parameter const *template_parameter = get_template_parameter(*m_animated_parameters.get_element(animated_parameter_index));
		unsigned long bitmap_xforms_applied = 0;
		s_shader_postprocess_animated_parameter *animated_parameter = tag_block_add<s_shader_postprocess_animated_parameter>(&shader->parameters);

		tag_block_index_new(animated_parameter->overlay_references, shader->overlay_references);

		if (shader_parameter)
		{
			if (template_parameter)
			{
				for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
				{
					s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

					if (animation_property_allowed(animation_property->type, template_parameter))
					{
						long bitmap_transform_type = get_bitmap_transform_type(animation_property->type);

						add_overlay(shader, &animated_parameter->overlay_references, animation_property);

						if (shader_parameter->type == _shader_parameter_type_bitmap)
						{
							match_assert(THIS_FILE, 6214, !TEST_BIT(bitmap_xforms_applied, bitmap_transform_type));

							SET_FLAG(bitmap_xforms_applied, bitmap_transform_type, true);

							if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
							{
								bitmap_xforms_applied |= FLAG(_shader_bitmap_transform_type_scale_y) | FLAG(_shader_bitmap_transform_type_scale_z);
							}
						}
					}
				}

				if (shader_parameter->animation_properties.count == 0)
				{
					switch (template_parameter->type)
					{
					case _shader_parameter_type_value:
						add_constant_value_overlay(shader, &animated_parameter->overlay_references, shader_parameter->value);
						break;
					case _shader_parameter_type_color:
						add_constant_color_overlay(shader, &animated_parameter->overlay_references, real_rgb_color_to_pixel32(&shader_parameter->color));
						break;
					}
				}

				if (shader_parameter->type == _shader_parameter_type_bitmap)
				{
					for (long bitmap_transform_type = 0; bitmap_transform_type < k_shader_bitmap_transform_type_count; bitmap_transform_type++)
					{
						if (!TEST_BIT(bitmap_xforms_applied, bitmap_transform_type))
						{
							add_constant_overlay(shader, &animated_parameter->overlay_references, (short)bitmap_transform_type, get_default_bitmap_transform(template_parameter, bitmap_transform_type));
						}
					}
				}
			}
		}
		else if (template_parameter)
		{
			switch (template_parameter->type)
			{
			case _shader_parameter_type_bitmap:
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_scale_x, template_parameter->bitmap_scale);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_scale_y, template_parameter->bitmap_scale);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_scale_z, template_parameter->bitmap_scale);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_translation_x, 0.0f);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_translation_y, 0.0f);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_translation_z, 0.0f);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_rotation_angle, 0.0f);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_rotation_axis_x, 0.0f);
				add_constant_overlay(shader, &animated_parameter->overlay_references, _shader_bitmap_transform_type_rotation_axis_y, 0.0f);
				break;
			case _shader_parameter_type_value:
				add_constant_value_overlay(shader, &animated_parameter->overlay_references, template_parameter->default_value);
				break;
			case _shader_parameter_type_color:
				add_constant_color_overlay(shader, &animated_parameter->overlay_references, real_rgb_color_to_pixel32(&template_parameter->default_color));
				break;
			}
		}
	}
}

void c_shader_postprocess_builder_new::initialize_pass_implementation(s_shader_pass_postprocess_implementation_new *implementation) const
{
	tag_block_index_new(implementation->textures, m_pass_postprocess_definition->textures);
	tag_block_index_new(implementation->render_states, m_pass_postprocess_definition->render_states);
	tag_block_index_new(implementation->texture_states, m_pass_postprocess_definition->texture_states);
	csmemset(m_pass_postprocess_implementation->pixel_shader, 0, sizeof(m_pass_postprocess_implementation->pixel_shader));
	tag_block_index_new(implementation->ps_fragments, m_pass_postprocess_definition->ps_fragments);
	tag_block_index_new(implementation->ps_permutations, m_pass_postprocess_definition->ps_permutations);
	tag_block_index_new(implementation->ps_combiners, m_pass_postprocess_definition->ps_combiners);
	csmemset(m_pass_postprocess_implementation->required_color_externs, 0, sizeof(m_pass_postprocess_implementation->required_color_externs));
	csmemset(m_pass_postprocess_implementation->required_value_externs, 0, sizeof(m_pass_postprocess_implementation->required_value_externs));
	csmemset(m_pass_postprocess_implementation->required_switch_externs, 0, sizeof(m_pass_postprocess_implementation->required_switch_externs));
	csmemset(&m_pass_postprocess_implementation->required_texture_externs, 0, sizeof(m_pass_postprocess_implementation->required_texture_externs));
	tag_block_index_new(implementation->render_state_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(implementation->texture_state_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(implementation->pixel_constant_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(implementation->vertex_constant_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(implementation->ps_constants, m_pass_postprocess_definition->constants);
	tag_block_index_new(implementation->vs_constants, m_pass_postprocess_definition->constants);
	tag_block_index_new(implementation->ps_constant_info, m_pass_postprocess_definition->constant_info);
	tag_block_index_new(implementation->vs_constant_info, m_pass_postprocess_definition->constant_info);
	tag_block_index_new(implementation->render_state_info, m_pass_postprocess_definition->constant_info);
	tag_block_index_new(implementation->texture_state_info, m_pass_postprocess_definition->constant_info);
}

bool c_shader_postprocess_builder_new::build_render_states(void)
{
	static unsigned long front_faces[k_shader_state_front_face_count] =
	{
		XBOX_D3DFRONT_CW,
		XBOX_D3DFRONT_CCW
	};
	static unsigned long cull_modes[k_shader_state_cull_mode_count] =
	{
		XBOX_D3DCULL_NONE,
		XBOX_D3DCULL_CW,
		XBOX_D3DCULL_CCW
	};
	static unsigned long compare_functions[k_shader_state_compare_function_count] =
	{
		XBOX_D3DCMP_NEVER,
		XBOX_D3DCMP_LESS,
		XBOX_D3DCMP_EQUAL,
		XBOX_D3DCMP_LESSEQUAL,
		XBOX_D3DCMP_GREATER,
		XBOX_D3DCMP_NOTEQUAL,
		XBOX_D3DCMP_GREATEREQUAL,
		XBOX_D3DCMP_ALWAYS
	};
	static unsigned long blend_functions[k_shader_state_blend_function_count] =
	{
		XBOX_D3DBLENDOP_ADD,
		XBOX_D3DBLENDOP_SUBTRACT,
		XBOX_D3DBLENDOP_REVSUBTRACT,
		XBOX_D3DBLENDOP_MIN,
		XBOX_D3DBLENDOP_MAX,
		XBOX_D3DBLENDOP_ADDSIGNED,
		XBOX_D3DBLENDOP_REVSUBTRACTSIGNED,
		NONE
	};
	static unsigned long blend_factors[k_shader_state_blend_factor_count] =
	{
		XBOX_D3DBLEND_ZERO,
		XBOX_D3DBLEND_ONE,
		XBOX_D3DBLEND_SRCCOLOR,
		XBOX_D3DBLEND_INVSRCCOLOR,
		XBOX_D3DBLEND_SRCALPHA,
		XBOX_D3DBLEND_INVSRCALPHA,
		XBOX_D3DBLEND_DESTCOLOR,
		XBOX_D3DBLEND_INVDESTCOLOR,
		XBOX_D3DBLEND_DESTALPHA,
		XBOX_D3DBLEND_INVDESTALPHA,
		XBOX_D3DBLEND_SRCALPHASAT,
		XBOX_D3DBLEND_CONSTANTCOLOR,
		XBOX_D3DBLEND_INVCONSTANTCOLOR,
		XBOX_D3DBLEND_CONSTANTALPHA,
		XBOX_D3DBLEND_INVCONSTANTALPHA
	};
	static unsigned long color_write_enable[k_shader_state_channels_count] =
	{
		XBOX_D3DCOLORWRITEENABLE_ALL,
		XBOX_D3DCOLORWRITEENABLE_COLOR,
		XBOX_D3DCOLORWRITEENABLE_ALPHA,
		0
	};
	s_shader_state const *state = &m_source_implementation->state;

	if (state->channels != _shader_state_channels_custom)
	{
		match_assert(THIS_FILE, 6563, state->channels>=0 && state->channels<NUMBEROF(color_write_enable));

		add_render_state(XBOX_D3DRS_COLORWRITEENABLE, color_write_enable[state->channels]);
	}
	else if (state->channels_state.count > 0)
	{
		s_shader_state_channels_state const *channels_state = TAG_BLOCK_GET_ELEMENT(&state->channels_state, 0, s_shader_state_channels_state);
		unsigned long channels = 0;

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_red_bit))
		{
			channels |= XBOX_D3DCOLORWRITEENABLE_RED;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_green_bit))
		{
			channels |= XBOX_D3DCOLORWRITEENABLE_GREEN;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_blue_bit))
		{
			channels |= XBOX_D3DCOLORWRITEENABLE_BLUE;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_alpha_bit))
		{
			channels |= XBOX_D3DCOLORWRITEENABLE_ALPHA;
		}

		add_render_state(XBOX_D3DRS_COLORWRITEENABLE, channels);
	}
	else
	{
		add_render_state(XBOX_D3DRS_COLORWRITEENABLE, XBOX_D3DCOLORWRITEENABLE_ALL);
	}

	if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_custom)
	{
		unsigned long src_blend[k_shader_state_alpha_blend_mode_count] =
		{
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_DESTCOLOR,
			XBOX_D3DBLEND_DESTALPHA,
			XBOX_D3DBLEND_SRCALPHA,
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_SRCALPHA,
			XBOX_D3DBLEND_ONE
		};
		unsigned long destination_blend_factors[k_shader_state_alpha_blend_mode_count] =
		{
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_ZERO,
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_ONE,
			XBOX_D3DBLEND_INVSRCALPHA,
			XBOX_D3DBLEND_INVSRCALPHA,
			XBOX_D3DBLEND_ONE
		};

		add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);

		if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_disabled)
		{
			add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, true);
			add_render_state(XBOX_D3DRS_SRCBLEND, src_blend[state->alpha_blend_mode]);
			add_render_state(XBOX_D3DRS_DESTBLEND, destination_blend_factors[state->alpha_blend_mode]);
			add_render_state(XBOX_D3DRS_BLENDOP, XBOX_D3DBLENDOP_ADD);
		}
		else
		{
			add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
		}
	}
	else
	{
		if (state->alpha_blend_state.count > 0)
		{
			s_shader_state_alpha_blend_state const *alpha_blend_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_blend_state, 0, s_shader_state_alpha_blend_state);

			if (alpha_blend_state->blend_function != _shader_state_blend_function_logic_op)
			{
				add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
				add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, true);
				add_render_state(XBOX_D3DRS_SRCBLEND, blend_factors[alpha_blend_state->source_blend_factor]);
				add_render_state(XBOX_D3DRS_DESTBLEND, blend_factors[alpha_blend_state->destination_blend_factor]);
				add_render_state(XBOX_D3DRS_BLENDOP, blend_functions[alpha_blend_state->blend_function]);
				add_render_state(XBOX_D3DRS_BLENDCOLOR, alpha_blend_state->blend_color);
			}
			else
			{
				add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
				add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_CLEAR | alpha_blend_state->logic_op_flags);
			}
		}
		else
		{
			add_render_state(XBOX_D3DRS_ALPHABLENDENABLE, false);
			add_render_state(XBOX_D3DRS_LOGICOP, XBOX_D3DLOGICOP_NONE);
		}
	}

	if (state->depth_mode != _shader_state_depth_mode_custom)
	{
		switch (state->depth_mode)
		{
		case _shader_state_depth_mode_disabled:
			add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_FALSE);
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque:
			add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
			add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_EQUAL);
			add_render_state(XBOX_D3DRS_ZWRITEENABLE, false);
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque_write:
			add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
			add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
			add_render_state(XBOX_D3DRS_ZWRITEENABLE, true);
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
			break;
		case _shader_state_depth_mode_default_transparent:
			add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_USEW);
			add_render_state(XBOX_D3DRS_ZFUNC, XBOX_D3DCMP_LESSEQUAL);
			add_render_state(XBOX_D3DRS_ZWRITEENABLE, false);
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
			break;
		default:
			match_unreachable(THIS_FILE, 6712);
		}
	}
	else
	{
		if (state->depth_state.count > 0)
		{
			unsigned long depth_buffer_modes[k_shader_state_depth_buffer_mode_count] =
			{
				XBOX_D3DZB_TRUE,
				XBOX_D3DZB_USEW
			};
			s_shader_state_depth_state const *depth_state = TAG_BLOCK_GET_ELEMENT(&state->depth_state, 0, s_shader_state_depth_state);

			add_render_state(XBOX_D3DRS_ZENABLE, depth_buffer_modes[depth_state->mode]);
			add_render_state(XBOX_D3DRS_ZFUNC, compare_functions[depth_state->compare_function]);
			add_render_state(XBOX_D3DRS_ZWRITEENABLE, TEST_FLAG(depth_state->flags, _shader_state_depth_write_bit));
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
		}
		else
		{
			add_render_state(XBOX_D3DRS_ZENABLE, XBOX_D3DZB_FALSE);
			add_render_state(XBOX_D3DRS_ZBIAS, 0);
		}
	}

	if (state->alpha_test_state.count > 0)
	{
		s_shader_state_alpha_test_state const *alpha_test_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_test_state, 0, s_shader_state_alpha_test_state);
		unsigned long sample_alpha = 0;

		add_render_state(XBOX_D3DRS_ALPHATESTENABLE, TEST_FLAG(alpha_test_state->flags, _shader_state_alpha_test_enabled_bit));
		add_render_state(XBOX_D3DRS_ALPHAREF, PIN(alpha_test_state->reference, 0, UNSIGNED_CHAR_MAX));
		add_render_state(XBOX_D3DRS_ALPHAFUNC, compare_functions[alpha_test_state->compare_function]);

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_coverage_bit))
		{
			sample_alpha |= XBOX_D3DSAMPLEALPHA_TOCOVERAGE;
		}

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_one_bit))
		{
			sample_alpha |= XBOX_D3DSAMPLEALPHA_TOONE;
		}

		add_render_state(XBOX_D3DRS_SAMPLEALPHA, sample_alpha);
	}
	else
	{
		add_render_state(XBOX_D3DRS_ALPHATESTENABLE, false);
		add_render_state(XBOX_D3DRS_SAMPLEALPHA, 0);
	}

	if (state->cull_state.count > 0)
	{
		s_shader_state_cull_state const *cull_state = TAG_BLOCK_GET_ELEMENT(&state->cull_state, 0, s_shader_state_cull_state);

		add_render_state(XBOX_D3DRS_CULLMODE, cull_modes[cull_state->mode]);
		add_render_state(XBOX_D3DRS_FRONTFACE, front_faces[cull_state->front_face]);
	}
	else
	{
		add_render_state(XBOX_D3DRS_CULLMODE, XBOX_D3DCULL_CW);
		add_render_state(XBOX_D3DRS_FRONTFACE, XBOX_D3DFRONT_CW);
	}

	tag_block_index_new(m_pass_postprocess_implementation->render_state_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(m_pass_postprocess_implementation->render_state_info, m_pass_postprocess_definition->constant_info);


	for (long constant_index = 0; constant_index < state->constants.count; constant_index++)
	{
		s_shader_state_constant const *constant = TAG_BLOCK_GET_ELEMENT(&state->constants, constant_index, s_shader_state_constant);

		add_render_state_parameter(constant->constant, constant->source_parameter_name);
	}

	return true;
}

bool c_shader_postprocess_builder_new::build_texture_states(void)
{
	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_postprocess_texture_state *new_texture_state = tag_block_index_add_element<s_shader_pass_postprocess_texture_state>(&m_pass_postprocess_definition->texture_states, m_pass_postprocess_implementation->texture_states);
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		s_shader_texture_state const *texture_state = &texture->state;
		s_shader_texture_state_filter_state const *filter_state = NULL;
		bool default_anisotropy = false;
		bool default_mipmap_bias = false;
		bool default_maximum_mipmap_index = false;
		long address_mode = NONE;
		long mag_filter = NONE;
		long min_filter = NONE;
		long mip_filter = NONE;
		long coordinate_count = 0;

		if (texture_state->filter_state.count > 0)
		{
			filter_state = TAG_BLOCK_GET_ELEMENT(&texture_state->filter_state, 0, s_shader_texture_state_filter_state);
		}

		switch (texture->mode)
		{
		case _pixel_shader_texture_mode_2d:
		case _pixel_shader_texture_mode_2d_dependent_ar:
		case _pixel_shader_texture_mode_2d_dependent_gb:
		case _pixel_shader_texture_mode_2d_bumpenv:
		case _pixel_shader_texture_mode_2d_bumpenv_luminance:
		case _pixel_shader_texture_mode_dot_product_2d:
		case _pixel_shader_texture_mode_dot_product_zw:
			coordinate_count = 2;
			break;
		case _pixel_shader_texture_mode_3d:
		case _pixel_shader_texture_mode_3d_brdf:
		case _pixel_shader_texture_mode_dot_product_3d:
			coordinate_count = 3;
			break;
		case _pixel_shader_texture_mode_cube_map:
		case _pixel_shader_texture_mode_dot_product_cube_map:
		case _pixel_shader_texture_mode_dot_reflect_diffuse:
		case _pixel_shader_texture_mode_dot_reflect_specular:
		case _pixel_shader_texture_mode_dot_reflect_specular_const:
			coordinate_count = 3;
			address_mode = XBOX_D3DTADDRESS_CLAMP;
			break;
		case _pixel_shader_texture_mode_passthrough:
		case _pixel_shader_texture_mode_texkill:
		case _pixel_shader_texture_mode_dot_product:
		case _pixel_shader_texture_mode_none:
			coordinate_count = 0;
			break;
		default:
			match_unreachable(THIS_FILE, 6859);
		}

		if (texture->source_extern != _shader_texture_extern_none)
		{
			address_mode = k_shader_texture_extern_definitions[texture->source_extern].address_mode;
			default_anisotropy = true;
			default_mipmap_bias = true;
			default_maximum_mipmap_index = true;
			min_filter = k_shader_texture_extern_definitions[texture->source_extern].min_filter;
			mag_filter = k_shader_texture_extern_definitions[texture->source_extern].mag_filter;
			mip_filter = k_shader_texture_extern_definitions[texture->source_extern].mip_filter;
		}

		for (long coordinate_index = 0; coordinate_index < coordinate_count; coordinate_index++)
		{
			if (address_mode != NONE)
			{
				new_texture_state->address[coordinate_index] = (byte)address_mode;
			}
			else if (texture_state->address_state.count > 0)
			{
				s_shader_texture_state_address_state const *address_state = TAG_BLOCK_GET_ELEMENT(&texture_state->address_state, 0, s_shader_texture_state_address_state);
				long source_address_mode = NONE;
				unsigned long value = NONE;

				switch (coordinate_index)
				{
				case 0: source_address_mode = address_state->u_address_mode; break;
				case 1: source_address_mode = address_state->v_address_mode; break;
				case 2: source_address_mode = address_state->w_address_mode; break;
				default:
					match_unreachable(THIS_FILE, 6900);
				}

				switch (source_address_mode)
				{
				case _shader_texture_state_address_mode_wrap: value = XBOX_D3DTADDRESS_WRAP; break;
				case _shader_texture_state_address_mode_mirror: value = XBOX_D3DTADDRESS_MIRROR; break;
				case _shader_texture_state_address_mode_clamp: value = XBOX_D3DTADDRESS_CLAMP; break;
				case _shader_texture_state_address_mode_border: value = XBOX_D3DTADDRESS_BORDER; break;
				case _shader_texture_state_address_mode_clamp_to_edge: value = XBOX_D3DTADDRESS_CLAMPTOEDGE; break;
				default:
					match_unreachable(THIS_FILE, 6921);
				}

				new_texture_state->address[coordinate_index] = (byte)value;
			}
			else if (texture->source_parameter_name != 0 || texture->source_extern != _shader_texture_extern_none)
			{
				new_texture_state->address[coordinate_index] = XBOX_D3DTADDRESS_WRAP;
			}
			else
			{
				new_texture_state->address[coordinate_index] = XBOX_D3DTADDRESS_CLAMP;
			}
		}

		for (long coordinate_index = coordinate_count; coordinate_index < 3; coordinate_index++)
		{
			if (address_mode != NONE)
			{
				new_texture_state->address[coordinate_index] = (byte)address_mode;
			}
			else if (texture->source_parameter_name != 0 || texture->source_extern != _shader_texture_extern_none)
			{
				new_texture_state->address[coordinate_index] = XBOX_D3DTADDRESS_WRAP;
			}
			else
			{
				new_texture_state->address[coordinate_index] = XBOX_D3DTADDRESS_CLAMP;
			}
		}

		for (long filter_index = 0; filter_index < 3; filter_index++)
		{
			long filter = NONE;
			unsigned long value = NONE;

			switch (filter_index)
			{
			case 0:
				filter = filter_state ? filter_state->mag_filter : _shader_texture_state_filter_linear;
				value = mag_filter;
				break;
			case 1:
				filter = filter_state ? filter_state->min_filter : _shader_texture_state_filter_linear;
				value = min_filter;
				break;
			case 2:
				filter = filter_state ? filter_state->mip_filter : _shader_texture_state_filter_linear;
				value = mip_filter;
				break;
			default:
				match_unreachable(THIS_FILE, 6977);
			}

			if (value == NONE)
			{
				switch (filter)
				{
				case _shader_texture_state_filter_none: value = XBOX_D3DTEXF_NONE; break;
				case _shader_texture_state_filter_point: value = XBOX_D3DTEXF_POINT; break;
				case _shader_texture_state_filter_linear: value = XBOX_D3DTEXF_LINEAR; break;
				case _shader_texture_state_filter_anisotropic: value = XBOX_D3DTEXF_ANISOTROPIC; break;
				case _shader_texture_state_filter_quincunx: value = XBOX_D3DTEXF_QUINCUNX; break;
				case _shader_texture_state_filter_gaussian_cubic: value = XBOX_D3DTEXF_GAUSSIANCUBIC; break;
				default:
					match_unreachable(THIS_FILE, 7005);
				}
			}

			switch (filter_index)
			{
			case 0: new_texture_state->magnification_filter = value; break;
			case 1: new_texture_state->minification_filter = value; break;
			case 2: new_texture_state->mipmap_filter = value; break;
			}
		}

		real mipmap_bias = 0.0f;
		if (filter_state && !default_mipmap_bias)
		{
			mipmap_bias = filter_state->mipmap_bias;
		}
		new_texture_state->mipmap_lod_bias = mipmap_bias;

		unsigned long maximum_mipmap_index = 0;
		if (filter_state && !default_maximum_mipmap_index)
		{
			maximum_mipmap_index = filter_state->maximum_mipmap_index;
		}
		new_texture_state->maximum_mipmap_level = maximum_mipmap_index;

		unsigned long anisotropy = 0;
		if (filter_state && !default_anisotropy)
		{
			switch (filter_state->anisotropy)
			{
			case _shader_texture_state_anisotropy_none: anisotropy = 1; break;
			case _shader_texture_state_anisotropy_2_tap: anisotropy = 2; break;
			case _shader_texture_state_anisotropy_3_tap: anisotropy = 3; break;
			case _shader_texture_state_anisotropy_4_tap: anisotropy = 4; break;
			default:
				match_unreachable(THIS_FILE, 7062);
			}
		}
		new_texture_state->maximum_anisotropy = anisotropy;

		if (texture_state->kill_state.count > 0)
		{
			s_shader_texture_state_kill_state const *kill_state = TAG_BLOCK_GET_ELEMENT(&texture_state->kill_state, 0, s_shader_texture_state_kill_state);

			new_texture_state->alpha_kill = TEST_FLAG(kill_state->flags, _shader_texture_state_alpha_kill_bit) ? XBOX_D3DTALPHAKILL_ENABLE : XBOX_D3DTALPHAKILL_DISABLE;

			switch (kill_state->colorkey_mode)
			{
			case _shader_texture_state_colorkey_mode_disabled:
				new_texture_state->color_key_operation = XBOX_D3DTCOLORKEYOP_DISABLE;
				new_texture_state->color_key_color = 0;
				break;
			case _shader_texture_state_colorkey_mode_zero_alpha:
				new_texture_state->color_key_operation = XBOX_D3DTCOLORKEYOP_ALPHA;
				new_texture_state->color_key_color = kill_state->colorkey_color;
				break;
			case _shader_texture_state_colorkey_mode_zero_argb:
				new_texture_state->color_key_operation = XBOX_D3DTCOLORKEYOP_RGBA;
				new_texture_state->color_key_color = kill_state->colorkey_color;
				break;
			case _shader_texture_state_colorkey_mode_kill:
				new_texture_state->color_key_operation = XBOX_D3DTCOLORKEYOP_KILL;
				new_texture_state->color_key_color = kill_state->colorkey_color;
				break;
			}
		}
		else
		{
			new_texture_state->alpha_kill = XBOX_D3DTALPHAKILL_DISABLE;
			new_texture_state->color_key_operation = XBOX_D3DTCOLORKEYOP_DISABLE;
			new_texture_state->color_key_color = 0;
		}

		if (texture_state->misc_state.count > 0)
		{
			s_shader_texture_state_misc_state const *misc_state = TAG_BLOCK_GET_ELEMENT(&texture_state->misc_state, 0, s_shader_texture_state_misc_state);

			unsigned long color_sign = 0;
			new_texture_state->border_color = misc_state->border_color;

			if (TEST_FLAG(misc_state->component_sign_flags, 0))
			{
				color_sign |= XBOX_D3DTSIGN_RSIGNED;
			}

			if (TEST_FLAG(misc_state->component_sign_flags, 1))
			{
				color_sign |= XBOX_D3DTSIGN_GSIGNED;
			}

			if (TEST_FLAG(misc_state->component_sign_flags, 2))
			{
				color_sign |= XBOX_D3DTSIGN_BSIGNED;
			}

			if (TEST_FLAG(misc_state->component_sign_flags, 3))
			{
				color_sign |= XBOX_D3DTSIGN_ASIGNED;
			}

			new_texture_state->color_sign = color_sign;
		}
		else
		{
			new_texture_state->border_color = 0;
			new_texture_state->color_sign = 0;
		}
	}

	tag_block_index_new(m_pass_postprocess_implementation->texture_state_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(m_pass_postprocess_implementation->texture_state_info, m_pass_postprocess_definition->constant_info);

	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_texture_state const *texture_state = &TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture)->state;

		for (long constant_index = 0; constant_index < texture_state->constants.count; constant_index++)
		{
			s_shader_state_constant const *constant = TAG_BLOCK_GET_ELEMENT(&texture_state->constants, constant_index, s_shader_state_constant);

			add_texture_state_parameter((byte)texture_index, constant->constant, constant->source_parameter_name);
		}
	}

	return true;
}

bool c_shader_postprocess_builder_new::build_textures(void)
{
	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		long parameter_index = find_bitmap_parameter(texture->source_parameter_name);

		add_texture((word)texture_index, (char)parameter_index, texture->source_extern);
	}

	return true;
}

/* nothing calls these two, their names are guesses */
bool c_shader_postprocess_builder_new::build_vertex_shader(void)
{
	return true;
}

bool c_shader_postprocess_builder_new::bitmap_is_dynamic(long texture_index) const
{
	return false;
}

bool c_shader_postprocess_builder_new::build_pixel_shader(void)
{
	bool success;

	match_assert(THIS_FILE, 7258, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 7259, m_pass_postprocess_implementation!=NULL);

	csmemset(m_pass_postprocess_implementation->pixel_shader, 0, sizeof(m_pass_postprocess_implementation->pixel_shader));

	success = build_pixel_shader_texture_modes();
	success = success && build_pixel_shader_combiners();

	return success;
}

bool c_shader_postprocess_builder_new::build_vertex_shader_constants(void)
{
	bool success = true;

	tag_block_index_new(m_pass_postprocess_implementation->vs_constant_info, m_pass_postprocess_definition->constant_info);
	tag_block_index_new(m_pass_postprocess_implementation->vs_constants, m_pass_postprocess_definition->constants);
	tag_block_index_new(m_pass_postprocess_implementation->vertex_constant_externs, m_pass_postprocess_definition->externs);

	for (long constant_index = 0; constant_index < m_source_implementation->vertex_shader_constants.count && success; constant_index++)
	{
		s_shader_pass_constant const *source_constant = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->vertex_shader_constants, constant_index, s_shader_pass_constant);
		s_shader_constant_info vertex_constant;

		vertex_constant.vertex_constant.constant_index = source_constant->register_index;
		vertex_constant.vertex_constant.register_bank = source_constant->register_bank;
		vertex_constant.vertex_constant.transform_index = find_bitmap_parameter(source_constant->parameter_name);
		vertex_constant.vertex_constant.component_mask = source_constant->component_mask;
		vertex_constant.vertex_constant.texture_stage_index = source_constant->scale_by_texture_stage;

		if (vertex_constant.vertex_constant.texture_stage_index != 0)
		{
			word texture_stage_index = vertex_constant.vertex_constant.texture_stage_index - 1;

			if (texture_stage_index < m_source_implementation->textures.count)
			{
				s_shader_pass_texture const *source_texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_stage_index, s_shader_pass_texture);
				short bitmap_parameter_index = find_bitmap_parameter(source_texture->source_parameter_name);

				if (bitmap_parameter_index != NONE)
				{
					for (long texture_index = 0; texture_index < m_pass_postprocess_implementation->textures.count; texture_index++)
					{
						s_shader_pass_postprocess_texture_new *texture = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->textures, texture_index + m_pass_postprocess_implementation->textures.start_index, s_shader_pass_postprocess_texture_new);

						if (texture->bitmap_parameter_index == bitmap_parameter_index)
						{
							texture->flags |= FLAG(_shader_postprocess_texture_scales_vertex_constant_bit);
						}
					}
				}
			}
			else
			{
				vertex_constant.vertex_constant.texture_stage_index = 0;
			}
		}

		success = add_vertex_constant(source_constant->parameter_name, &vertex_constant);
	}

	return true;
}

bool c_shader_postprocess_builder_new::build_default_render_states(void)
{
	match_assert(THIS_FILE, 8265, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 8266, m_pass_postprocess_implementation!=NULL);

	tag_block_index_new(m_pass_postprocess_implementation->default_render_states, m_pass_postprocess_definition->render_states);

	long render_state_index = 0;

	while (render_state_index < m_pass_postprocess_implementation->render_states.count)
	{
		s_render_state const *render_state = m_pass_postprocess_definition->get_render_state(m_pass_postprocess_implementation->render_states.start_index + render_state_index);
		s_render_state const *default_render_state = get_default_render_state(render_state->state_index);

		if (default_render_state)
		{
			if (default_render_state->value == render_state->value)
			{
				tag_block_delete_element(&m_pass_postprocess_definition->render_states, m_pass_postprocess_implementation->render_states.start_index + render_state_index);
				m_pass_postprocess_implementation->render_states.count--;
				m_pass_postprocess_implementation->default_render_states.start_index--;
			}
			else
			{
				*tag_block_index_add_element<s_render_state>(&m_pass_postprocess_definition->render_states, m_pass_postprocess_implementation->default_render_states) = *default_render_state;
				render_state_index++;
			}
		}
		else
		{
			render_state_index++;
		}
	}

	return true;
}

bool c_shader_postprocess_builder_new::build_pixel_shader_texture_modes(void)
{
	long texture_modes[k_pixel_shader_texture_stage_count] = { NONE, NONE, NONE, NONE };
	long dot_mappings[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };
	long input_stages[k_pixel_shader_texture_stage_count] = { 0, 0, 0, 0 };

	match_assert(THIS_FILE, 7413, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 7414, m_pass_postprocess_implementation!=NULL);

	if (m_source_implementation->pixel_shader_code.size > 1)
	{
		for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
		{
			s_shader_pass_texture *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);

			texture_modes[texture_index] = texture->mode;
			dot_mappings[texture_index] = texture->dot_mapping;
			input_stages[texture_index] = texture->input_stage;
			texture->bitmap_type = (word)shader_bitmap_type_from_texture_mode(texture->mode);
		}
	}

	build_pixel_shader_texture_stages(texture_modes, dot_mappings, input_stages, (XBOX_D3DPixelShaderDef *)m_pass_postprocess_implementation->pixel_shader);

	return true;
}

bool pixel_shader_permutation_new_compare(s_pixel_shader_permutation_new const *a, s_pixel_shader_permutation_new const *b, void const *data)
{
	return a->enum_index > b->enum_index;
}

bool c_shader_postprocess_builder_new::build_pixel_shader_combiners(void)
{
	bool success = true;

	match_assert(THIS_FILE, 7456, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 7457, m_pass_postprocess_implementation!=NULL);

	tag_block_index_new(m_pass_postprocess_implementation->ps_constant_info, m_pass_postprocess_definition->constant_info);
	tag_block_index_new(m_pass_postprocess_implementation->ps_constants, m_pass_postprocess_definition->constants);
	tag_block_index_new(m_pass_postprocess_implementation->pixel_constant_externs, m_pass_postprocess_definition->externs);
	tag_block_index_new(m_pass_postprocess_implementation->ps_fragments, m_pass_postprocess_definition->ps_fragments);

	if (m_source_implementation->pixel_shader_code.size > 1)
	{
		long code_offset = 0;
		long line_index = 0;
		long register_pointer_count = 0;
		bool code_started = false;
		bool force_fragmented = false;
		bool finished = false;
		long old_permutation_count = m_pass_postprocess_definition->ps_permutations.count;
		long old_combiner_count = m_pass_postprocess_definition->ps_combiners.count;
		XBOX_D3DPixelShaderDef pixel_shader;
		s_parse_register_ptr register_pointers[_parse_register_maximum_user_defined_count];
		s_parse_combiner combiners[k_maximum_parse_combiners];
		s_pixel_shader_fragment *current_fragment;
		s_pixel_shader_permutation_new *current_permutation;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		current_fragment = tag_block_index_add_element<s_pixel_shader_fragment>(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments);
		current_fragment->switch_parameter_index = NONE;
		match_assert(THIS_FILE, 7485, m_pass_postprocess_implementation->ps_permutations.count<(1<<k_tag_block_index_start_bits)-1);
		match_assert(THIS_FILE, 7486, m_pass_postprocess_implementation->ps_combiners.count<(1<<k_tag_block_index_start_bits)-1);
		match_assert(THIS_FILE, 7487, m_pass_postprocess_implementation->ps_constants.count<(1<<k_tag_block_index_start_bits)-1);
		tag_block_index_new(current_fragment->permutations, m_pass_postprocess_definition->ps_permutations);
		current_permutation = tag_block_index_add_element<s_pixel_shader_permutation_new>(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations);
		current_permutation->enum_index = NONE;
		tag_block_index_new(current_permutation->combiners, m_pass_postprocess_definition->ps_combiners);

		while (success)
		{
			char code_buffer[16 * KILO] = "";
			char code_line[512];
			long code_buffer_offset = 0;
			char *argument = NULL;
			char *remaining = NULL;
			long line_type = NONE;

			while (success)
			{
				line_type = read_pixel_shader_code_line(&m_source_implementation->pixel_shader_code, &code_offset, code_line, sizeof(code_line), &line_index, &argument, &remaining);

				if (line_type == _pixel_shader_code_line_comment)
				{
					if (code_buffer_offset <= 0)
					{
						break;
					}
				}
				else if (line_type == _pixel_shader_code_line_code)
				{
					_snprintf(&code_buffer[code_buffer_offset], sizeof(code_buffer) - code_buffer_offset, "%s\n", code_line);
					code_buffer_offset += strlen(code_line) + 1;

					match_assert(THIS_FILE, 7530, code_buffer_offset<sizeof(code_buffer));
				}
				else
				{
					break;
				}
			}

			if (code_buffer_offset > 0)
			{
				long combiner_count = 0;
				long combiner_index;

				if (!parse_pixel_shader(m_name, code_buffer, register_pointers, register_pointer_count, line_index, combiners, &combiner_count, false))
				{
					success = false;
					break;
				}

				::build_pixel_shader(combiners, combiner_count, &pixel_shader);

				if (current_permutation)
				{
					for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
					{
						s_pixel_shader_combiner *combiner = tag_block_index_add_element<s_pixel_shader_combiner>(&m_pass_postprocess_definition->ps_combiners, current_permutation->combiners);

						*(unsigned long *)combiner->color_register_pointer_indices = 0;
						*(unsigned long *)combiner->alpha_register_pointer_indices = 0;

						if (combiners[combiner_index].general_combiner_flag)
						{
							match_assert(THIS_FILE, 7573, !combiners[combiner_index].final_combiner_flag);

							combiner->rgb_inputs = pixel_shader.PSRGBInputs[combiner_index];
							combiner->rgb_outputs = pixel_shader.PSRGBOutputs[combiner_index];
							combiner->alpha_inputs = pixel_shader.PSAlphaInputs[combiner_index];
							combiner->alpha_outputs = pixel_shader.PSAlphaOutputs[combiner_index];
							combiner->constant0 = pixel_shader.PSConstant0[combiner_index];
							combiner->constant1 = pixel_shader.PSConstant1[combiner_index];
							combiner->color_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].A_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].B_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].C_register[_parse_channel_color]);
							combiner->color_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].D_register[_parse_channel_color]);
							combiner->alpha_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].A_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].B_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].C_register[_parse_channel_alpha]);
							combiner->alpha_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].D_register[_parse_channel_alpha]);
						}
						else
						{
							match_assert(THIS_FILE, 7593, combiners[combiner_index].final_combiner_flag);
							match_assert(THIS_FILE, 7594, combiner_index==(combiner_count - 1));

							current_permutation->flags |= FLAG(_pixel_shader_permutation_has_final_combiner_bit);
							combiner->rgb_inputs = pixel_shader.PSFinalCombinerInputsABCD;
							combiner->rgb_outputs = 0;
							combiner->alpha_inputs = pixel_shader.PSFinalCombinerInputsEFG;
							combiner->alpha_outputs = 0;
							combiner->constant0 = pixel_shader.PSFinalCombinerConstant0;
							combiner->constant1 = pixel_shader.PSFinalCombinerConstant1;
							combiner->color_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_A_register);
							combiner->color_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_B_register);
							combiner->color_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_C_register);
							combiner->color_register_pointer_indices[3] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_D_register);
							combiner->alpha_register_pointer_indices[0] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_E_register);
							combiner->alpha_register_pointer_indices[1] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_F_register);
							combiner->alpha_register_pointer_indices[2] = (byte)REGISTER_POINTER_INDEX(combiners[combiner_index].final_alpha_register);
							combiner->alpha_register_pointer_indices[3] = 0;
						}
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected code", m_name, line_index);
					success = false;
				}

				for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
				{
					s_parse_combiner const *parse_combiner = &combiners[combiner_index];

					for (long constant_index = 0; constant_index < 2; constant_index++)
					{
						for (long component_index = 0; component_index < 4; component_index++)
						{
							char const *parameter_name = constant_index == 0 ? parse_combiner->C0_color_component_names[component_index] : parse_combiner->C1_color_component_names[component_index];
							long value_function = constant_index == 0 ? parse_combiner->C0_color_component_functions[component_index] : parse_combiner->C1_color_component_functions[component_index];

							if (parameter_name[0] != '\0')
							{
								string_id parameter_name_id = string_id_new(parameter_name);
								long parameter_index = find_pass_parameter(parameter_name_id);

								if (parameter_index != NONE)
								{
									match_assert(THIS_FILE, 7659, current_permutation);

									if (m_shader_pass_parameters.get_element(parameter_index)->type == _shader_parameter_type_value)
									{
										s_shader_constant_info constant;

										constant.pixel_constant.fragment_index = m_pass_postprocess_implementation->ps_fragments.count - 1;
										constant.pixel_constant.permutation_index = current_permutation->enum_index != NONE ? current_permutation->enum_index : 0;
										constant.pixel_constant.combiner_stage_index = parse_combiner->final_combiner_flag ? _shader_pass_pixel_shader_register_bank_final_combiner : combiner_index;
										constant.pixel_constant.constant_index = constant_index;
										constant.pixel_constant.component_mask = component_index;
										constant.pixel_constant.value_function = value_function;
										constant.pixel_constant.scale_bias = false;

										add_pixel_constant(parameter_name_id, &constant);
									}
									else
									{
										error(_error_category_shaders, _error_silent, "SHADER PASS '%s' has invalid parameter '%s' type as pixel shader constant in implementation %d", m_name, string_id_get_string_const(parameter_name_id), m_implementation_index);
									}
								}
								else
								{
									error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): parameter \"%s\" not found (type= VALUE)", m_name, line_index, parameter_name);
									success = false;
								}
							}
						}

						char const *parameter_name = constant_index == 0 ? parse_combiner->C0_color_name : parse_combiner->C1_color_name;
						long value_function = constant_index == 0 ? parse_combiner->C0_color_function : parse_combiner->C1_color_function;

						if (parameter_name[0] != '\0')
						{
							string_id parameter_name_id = string_id_new(parameter_name);
							long parameter_index = find_pass_parameter(parameter_name_id);

							if (parameter_index != NONE)
							{
								match_assert(THIS_FILE, 7709, current_permutation);

								if (m_shader_pass_parameters.get_element(parameter_index)->type == _shader_parameter_type_color)
								{
									s_shader_constant_info constant;

									constant.pixel_constant.fragment_index = m_pass_postprocess_implementation->ps_fragments.count - 1;
									constant.pixel_constant.permutation_index = current_permutation->enum_index != NONE ? current_permutation->enum_index : 0;
									constant.pixel_constant.combiner_stage_index = parse_combiner->final_combiner_flag ? _shader_pass_pixel_shader_register_bank_final_combiner : combiner_index;
									constant.pixel_constant.constant_index = constant_index;
									constant.pixel_constant.component_mask = _shader_component_mask_xyz_rgb_color;
									constant.pixel_constant.value_function = value_function;
									constant.pixel_constant.scale_bias = false;

									long source_extern = m_shader_pass_parameters.get_element(parameter_index)->source_extern;

									if (source_extern != 0)
									{
										constant.pixel_constant.scale_bias = BIT_VECTOR_TEST_FLAG(k_vector_colors, get_remapped_extern_index((word)source_extern));
									}

									add_pixel_constant(parameter_name_id, &constant);
								}
								else
								{
									error(_error_category_shaders, _error_silent, "SHADER PASS '%s' has invalid parameter '%s' type as pixel shader constant in implementation %d", m_name, string_id_get_string_const(parameter_name_id), m_implementation_index);
								}
							}
							else
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): parameter \"%s\" not found (type= COLOR)", m_name, line_index, parameter_name);
								success = false;
							}
						}
					}
				}
			}

			if (line_type != _pixel_shader_code_line_define_register_pointer && line_type != _pixel_shader_code_line_comment)
			{
				code_started = true;
			}

			switch (line_type)
			{
			case _pixel_shader_code_line_switch:
				if (argument && argument[0] == '$' && argument[1] != '\0' && current_fragment->switch_parameter_index == NONE)
				{
					long parameter_index = argument ? find_pass_parameter(argument + 1) : NONE;

					current_fragment = tag_block_index_add_element<s_pixel_shader_fragment>(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments);
					tag_block_index_new(current_fragment->permutations, m_pass_postprocess_definition->ps_permutations);
					current_permutation = NULL;

					if (parameter_index != NONE)
					{
						s_shader_pass_parameter const *parameter = &m_shader_pass_parameters.element(parameter_index);
						short extern_index;

						if (parameter->source_extern == 0 || parameter->type != _shader_parameter_type_switch)
						{
							error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): switch statements must have a switch parameter '%s' with a source extern", m_name, line_index, argument);
						}

						extern_index = parameter ? get_remapped_extern_index(parameter->source_extern) : NONE;
						current_fragment->switch_parameter_index = extern_index;
						BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_switch_externs, extern_index, true);
					}
					else
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): bad switch argument \"%s\"", m_name, line_index, argument);
						success = false;
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected switch, or bad argument", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_case:
			{
				long enum_index = argument ? atoi(argument) : NONE;

				if (current_fragment->switch_parameter_index == NONE || enum_index < 0)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected case, or bad argument", m_name, line_index);
					success = false;
					break;
				}

				match_assert(THIS_FILE, 7824, m_pass_postprocess_implementation->ps_combiners.count<(1<<k_tag_block_index_start_bits)-1);
				match_assert(THIS_FILE, 7825, m_pass_postprocess_implementation->ps_constants.count<(1<<k_tag_block_index_start_bits)-1);
				current_permutation = tag_block_index_add_element<s_pixel_shader_permutation_new>(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations);
				current_permutation->enum_index = (short)enum_index;
				tag_block_index_new(current_permutation->combiners, m_pass_postprocess_definition->ps_combiners);
				break;
			}
			case _pixel_shader_code_line_end_switch:
				if (current_fragment->switch_parameter_index != NONE)
				{
					current_fragment = tag_block_index_add_element<s_pixel_shader_fragment>(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments);
					current_fragment->switch_parameter_index = NONE;
					tag_block_index_new(current_fragment->permutations, m_pass_postprocess_definition->ps_permutations);
					current_permutation = tag_block_index_add_element<s_pixel_shader_permutation_new>(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations);
					current_permutation->enum_index = NONE;
					tag_block_index_new(current_permutation->combiners, m_pass_postprocess_definition->ps_combiners);
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected endswitch", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_define_register_pointer:
				if (!code_started)
				{
					if (!argument || argument[0] != '$' || argument[1] == '\0' || strlen(argument + 1) >= k_maximum_parse_variable_name_length)
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): bad register-ptr string", m_name, line_index);
						success = false;
					}
					else if (register_pointer_count >= NUMBEROF(register_pointers))
					{
						error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): too many register-ptrs (max= %d)", m_name, line_index, _parse_register_maximum_user_defined_count);
						success = false;
					}
					else
					{
						char const *name = argument + 1;

						for (long register_pointer_index = 0; register_pointer_index < register_pointer_count; register_pointer_index++)
						{
							if (strncmp(register_pointers[register_pointer_index].name, register_pointers[register_pointer_count].name, k_maximum_parse_variable_name_length) == 0)
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): duplicate register-ptrs with the same name \"%s\"", m_name, line_index, register_pointers[register_pointer_count].name);
								success = false;
								break;
							}
						}

						if (find_pass_parameter(name) != NONE)
						{
							error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr name conflict with parameter name \"%s\"", m_name, line_index, name);
							success = false;
						}

						csstrnzcpy(register_pointers[register_pointer_count].name, name, k_maximum_parse_variable_name_length);
						register_pointer_count++;
					}
				}
				else
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected register-ptr after start of code", m_name, line_index);
					success = false;
				}
				break;
			case _pixel_shader_code_line_set_register_pointer:
				if (!argument || argument[0] != '$' || argument[1] == '\0' || strlen(argument + 1) >= k_maximum_parse_variable_name_length || !remaining || strlen(remaining) >= 32)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr set string not found or too long", m_name, line_index);
					success = false;
				}
				else
				{
					match_assert(THIS_FILE, 7953, current_fragment);
					match_assert(THIS_FILE, 7954, current_permutation);

					for (long register_pointer_index = 0; register_pointer_index < register_pointer_count; register_pointer_index++)
					{
						if (strncmp(register_pointers[register_pointer_index].name, argument + 1, k_maximum_parse_variable_name_length) == 0)
						{
							break;
						}
					}

					/* register pointers were never finished: every use of one ends here */
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): register-ptr \"%s\" has not been defined", m_name, line_index, argument);
					success = false;
				}
				break;
			case _pixel_shader_code_line_force_fragmented:
				force_fragmented = true;
				break;
			case _pixel_shader_code_line_comment:
				break;
			case _pixel_shader_code_line_end:
				if (!current_fragment || current_fragment->switch_parameter_index != NONE)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unexpected end of code (missing endswitch?)", m_name, line_index);
					success = false;
				}
				finished = true;
				break;
			default:
				error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader (line #%d): unknown line type (maybe an unsupported compiler directive?)", m_name, line_index);
				success = false;
				break;
			}

			if (finished)
			{
				break;
			}
		}

		if (success)
		{
			if (force_fragmented ||
				m_pass_postprocess_implementation->ps_fragments.count != 1 ||
				current_fragment->switch_parameter_index != NONE ||
				current_fragment->permutations.count != 1 ||
				!current_permutation ||
				current_permutation->enum_index != NONE)
			{
				for (long fragment_index = m_pass_postprocess_implementation->ps_fragments.count - 1; success && fragment_index >= 0; fragment_index--)
				{
					current_fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments.start_index + fragment_index, s_pixel_shader_fragment);

					if (current_fragment->permutations.count != 1 ||
						TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations.start_index, s_pixel_shader_permutation_new)->enum_index != NONE)
					{
						long maximum_enum_index = NONE;
						unsigned long enum_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_pixel_shader_enum_values)];

						csmemset(enum_bitvector, 0, sizeof(enum_bitvector));

						for (long permutation_index = 0; permutation_index < current_fragment->permutations.count; permutation_index++)
						{
							current_permutation = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_permutations, permutation_index + current_fragment->permutations.start_index, s_pixel_shader_permutation_new);

							match_assert(THIS_FILE, 8160, current_permutation->enum_index>=0 && current_permutation->enum_index<sizeof(enum_bitvector)*8);

							maximum_enum_index = MAX(current_permutation->enum_index, maximum_enum_index);

							if (BIT_VECTOR_TEST_FLAG(enum_bitvector, current_permutation->enum_index))
							{
								error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: duplicate case #%d in fragment #%d", m_name, current_permutation->enum_index, fragment_index);
								success = false;
								break;
							}

							BIT_VECTOR_SET_FLAG(enum_bitvector, current_permutation->enum_index, true);
						}

						if (!success)
						{
							break;
						}

						if (maximum_enum_index != NONE)
						{
							for (long enum_index = 0; enum_index < maximum_enum_index; enum_index++)
							{
								if (!BIT_VECTOR_TEST_FLAG(enum_bitvector, enum_index))
								{
									tag_block_insert_element(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations.start_index);
									current_fragment->permutations.count++;
									current_permutation = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_permutations, current_fragment->permutations.start_index, s_pixel_shader_permutation_new);
									current_permutation->enum_index = (short)enum_index;
									tag_block_index_new(current_permutation->combiners, m_pass_postprocess_definition->ps_combiners);

									for (long later_fragment_index = fragment_index + 1; later_fragment_index < m_pass_postprocess_implementation->ps_fragments.count; later_fragment_index++)
									{
										s_pixel_shader_fragment *fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments.start_index + later_fragment_index, s_pixel_shader_fragment);

										fragment->permutations.start_index++;
									}
								}
							}

							qsort_elements((s_pixel_shader_permutation_new *)m_pass_postprocess_definition->ps_permutations.address + current_fragment->permutations.start_index, current_fragment->permutations.count, sizeof(s_pixel_shader_permutation_new), (sort_elements_compare_function)pixel_shader_permutation_new_compare, NULL);
						}
					}
				}

				for (long fragment_index = 0; fragment_index < m_pass_postprocess_implementation->ps_fragments.count - 1; fragment_index++)
				{
					current_fragment = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments.start_index + fragment_index, s_pixel_shader_fragment);

					for (long permutation_index = 0; permutation_index < current_fragment->permutations.count; permutation_index++)
					{
						if (TEST_FLAG(TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_permutations, permutation_index + current_fragment->permutations.start_index, s_pixel_shader_permutation_new)->flags, _pixel_shader_permutation_has_final_combiner_bit))
						{
							error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: final combiner present in ps fragment #%d", m_name, fragment_index);
							success = false;
							goto done;
						}
					}
				}
			}
			else
			{
				XBOX_D3DPixelShaderDef *result = (XBOX_D3DPixelShaderDef *)m_pass_postprocess_implementation->pixel_shader;

				result->PSCombinerCount = PS_COMBINERCOUNT(
					current_permutation->combiners.count - TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit),
					PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

				for (long combiner_index = 0; combiner_index < current_permutation->combiners.count; combiner_index++)
				{
					s_pixel_shader_combiner const *combiner = TAG_BLOCK_GET_ELEMENT(&m_pass_postprocess_definition->ps_combiners, combiner_index + current_permutation->combiners.start_index, s_pixel_shader_combiner);

					if (combiner_index >= current_permutation->combiners.count - 1 && TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit))
					{
						result->PSFinalCombinerInputsABCD = combiner->rgb_inputs;
						result->PSFinalCombinerInputsEFG = combiner->alpha_inputs;
						result->PSFinalCombinerConstant0 = combiner->constant0;
						result->PSFinalCombinerConstant1 = combiner->constant1;
					}
					else
					{
						result->PSRGBInputs[combiner_index] = combiner->rgb_inputs;
						result->PSRGBOutputs[combiner_index] = combiner->rgb_outputs;
						result->PSAlphaInputs[combiner_index] = combiner->alpha_inputs;
						result->PSAlphaOutputs[combiner_index] = combiner->alpha_outputs;
						result->PSConstant0[combiner_index] = combiner->constant0;
						result->PSConstant1[combiner_index] = combiner->constant1;
					}
				}

				if (!TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit))
				{
					result->PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(0, 0, 0, PS_REGISTER_R0);
					result->PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(0, 0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
				}

				tag_block_resize(&m_pass_postprocess_definition->ps_fragments, m_pass_postprocess_implementation->ps_fragments.start_index);
				tag_block_resize(&m_pass_postprocess_definition->ps_permutations, old_permutation_count);
				tag_block_resize(&m_pass_postprocess_definition->ps_combiners, old_combiner_count);
				m_pass_postprocess_implementation->ps_fragments.count = 0;

				if (register_pointer_count > 0)
				{
					error(_error_category_shaders, _error_silent, "### ERROR '%s' pixel shader: register-ptrs are not valid for non-fragmented pixel shader", m_name);
					success = false;
				}
			}
		}
	}

done:
	return success;
}

void c_shader_postprocess_builder_new::evaluate_constant(s_shader_pass_postprocess_constant_new const *constant, real_vector4d *result) const
{
	if (constant->component_mask < _shader_component_mask_x_uniform_scale)
	{
		if (constant->component_mask != _shader_component_mask_xyz_rgb_color)
		{
			result->n[constant->component_mask] = evaluate_value(constant->parameter_name);
		}
		else
		{
			real_rgb_color color;

			evaluate_color(constant->parameter_name, &color);
			result->i = color.red;
			result->j = color.green;
			result->k = color.blue;
		}
	}
	else
	{
		s_shader_bitmap_transform bitmap_transform;

		evaluate_bitmap_transform(constant->parameter_name, &bitmap_transform);
		real rotation_sine = 0.0f;
		real rotation_cosine = 1.0f;
		real scale_x = bitmap_transform.scale.i;
		real scale_y = bitmap_transform.scale.j;
		real_matrix4x3 matrix;

		csmemset(&matrix, 0, sizeof(matrix));

		if (!(fabs(bitmap_transform.rotation_angle) < k_real_epsilon))
		{
			rotation_sine = (real)sin(bitmap_transform.rotation_angle * k_2pi);
			rotation_cosine = (real)cos(bitmap_transform.rotation_angle * k_2pi);
		}

		matrix.forward.i = scale_x * rotation_cosine;
		matrix.left.i = -(scale_x * rotation_sine);
		matrix.position.x = (1.0f - rotation_cosine + rotation_sine) * scale_x * 0.5f + bitmap_transform.translation.i;
		matrix.forward.j = scale_y * rotation_sine;
		matrix.left.j = scale_y * rotation_cosine;
		matrix.position.y = (1.0f - rotation_cosine - rotation_sine) * scale_y * 0.5f + bitmap_transform.translation.j;
		matrix.up.k = bitmap_transform.scale.k;
		matrix.position.z = bitmap_transform.translation.k;

		switch (constant->component_mask)
		{
		case _shader_component_mask_x_uniform_scale:
		case _shader_component_mask_y_uniform_scale:
		case _shader_component_mask_z_uniform_scale:
		case _shader_component_mask_w_uniform_scale:
			result->n[constant->component_mask - _shader_component_mask_x_uniform_scale] = matrix.forward.i;
			break;
		case _shader_component_mask_xy_2d_scale:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			break;
		case _shader_component_mask_zw_2d_scale:
			result->k = matrix.forward.i;
			result->l = matrix.left.j;
			break;
		case _shader_component_mask_xy_2d_translation:
			result->i = matrix.position.x;
			result->j = matrix.position.y;
			break;
		case _shader_component_mask_zw_2d_translation:
			result->k = matrix.position.x;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			result->k = matrix.position.x;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.i;
			result->k = 0.0f;
			result->l = matrix.position.x;
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			result->i = matrix.forward.j;
			result->j = matrix.left.j;
			result->k = 0.0f;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyz_3d_scale:
			result->i = matrix.forward.i;
			result->j = matrix.left.j;
			result->k = matrix.up.k;
			break;
		case _shader_component_mask_xyz_3d_translation:
			result->i = matrix.position.x;
			result->j = matrix.position.y;
			result->k = matrix.position.z;
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
			result->i = matrix.forward.i;
			result->j = matrix.left.i;
			result->k = matrix.up.i;
			result->l = matrix.position.x;
			break;
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
			result->i = matrix.forward.j;
			result->j = matrix.left.j;
			result->k = matrix.up.j;
			result->l = matrix.position.y;
			break;
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			result->i = matrix.forward.k;
			result->j = matrix.left.k;
			result->k = matrix.up.k;
			result->l = matrix.position.z;
			break;
		default:
			match_unreachable(THIS_FILE, 7402);
		}
	}
}

void c_shader_postprocess_builder_new::evaluate_bitmap(s_shader_postprocess_bitmap_parameter const *parameter, s_shader_postprocess_bitmap_new *bitmap) const
{
	s_shader_parameter const *shader_parameter = get_shader_parameter(parameter->parameter_name, _shader_parameter_type_bitmap);
	s_shader_template_parameter const *template_parameter = get_template_parameter(parameter->parameter_name, _shader_parameter_type_bitmap);

	bitmap->bitmap_group_index = parameter->bitmap_group_index;
	bitmap->bitmap_index = 0;

	if (shader_parameter && template_parameter)
	{
		bitmap->bitmap_group_index = shader_parameter->bitmap.index;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property->type == _shader_animation_type_bitmap_index)
				{
					bitmap->bitmap_index = (long)animation_property->function.evaluate(0.0f, 0.0f);
					bitmap->bitmap_index = (long)animation_property->function.map_to_output_range((real)bitmap->bitmap_index);
					break;
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		bitmap->bitmap_group_index = template_parameter->default_bitmap.index;
	}

	if (bitmap->bitmap_group_index != NONE)
	{
		bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);
		bitmap_data const *data = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap->bitmap_index, bitmap_data);

		bitmap->log_bitmap_dimension = log((real)MAX(data->width, data->height)) * k_natural_log_2;
	}
	else
	{
		bitmap->log_bitmap_dimension = 0.0f;

		if (global_rasterizer_data)
		{
			bitmap->bitmap_group_index = global_rasterizer_data->default_textures[0].index;
		}
		else if (!strstr(string_id_get_string_const(parameter->parameter_name), "lightmap"))
		{
			error(_error_category_shaders, _error_silent, "WARNING: shader '%s' could not resolve bitmap '%s'", m_name, string_id_get_string_const(parameter->parameter_name));
		}
	}
}

real c_shader_postprocess_builder_new::evaluate_value(string_id name) const
{
	real value = 0.0f;
	s_shader_parameter const *shader_parameter = get_shader_parameter(name, _shader_parameter_type_value);
	s_shader_template_parameter const *template_parameter = get_template_parameter(name, _shader_parameter_type_value);

	if (shader_parameter && template_parameter)
	{
		value = shader_parameter->value;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property->type == _shader_animation_type_value)
				{
					value = animation_property->function.evaluate(0.0f, 0.0f);
					value = animation_property->function.map_to_output_range(value);
					break;
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		value = template_parameter->default_value;
	}

	return value;
}

void c_shader_postprocess_builder_new::evaluate_color(string_id name, real_rgb_color *color) const
{
	s_shader_parameter const *shader_parameter = get_shader_parameter(name, _shader_parameter_type_color);
	s_shader_template_parameter const *template_parameter = get_template_parameter(name, _shader_parameter_type_color);

	*color = *global_real_rgb_black;

	if (shader_parameter && template_parameter)
	{
		*color = shader_parameter->color;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property->type == _shader_animation_type_color)
				{
					real input = animation_property->function.evaluate(0.0f, 0.0f);

					animation_property->function.evaluate_color(input, color);
					break;
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		*color = template_parameter->default_color;
	}
}

void c_shader_postprocess_builder_new::evaluate_bitmap_transform(string_id name, s_shader_bitmap_transform *bitmap_transform) const
{
	s_shader_parameter const *shader_parameter = get_shader_parameter(name, _shader_parameter_type_bitmap);
	s_shader_template_parameter const *template_parameter = get_template_parameter(name, _shader_parameter_type_bitmap);

	csmemset(bitmap_transform, 0, sizeof(*bitmap_transform));

	if (shader_parameter && template_parameter)
	{
		real scale = template_parameter->bitmap_scale;

		if (fabs(scale) < k_real_epsilon)
		{
			scale = 1.0f;
		}

		bitmap_transform->n[_shader_bitmap_transform_type_scale_x] = scale;
		bitmap_transform->n[_shader_bitmap_transform_type_scale_y] = scale;
		bitmap_transform->n[_shader_bitmap_transform_type_scale_z] = scale;

		if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
		{
			for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

				if (animation_property_allowed(animation_property->type, template_parameter))
				{
					long transform_type = get_bitmap_transform_type(animation_property->type);

					if (transform_type != NONE)
					{
						bitmap_transform->n[transform_type] = animation_property->function.evaluate(0.0f, 0.0f);
						bitmap_transform->n[transform_type] = animation_property->function.map_to_output_range(bitmap_transform->n[transform_type]);

						if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
						{
							bitmap_transform->n[_shader_bitmap_transform_type_scale_y] = bitmap_transform->n[transform_type];
							bitmap_transform->n[_shader_bitmap_transform_type_scale_z] = bitmap_transform->n[transform_type];
						}
					}
				}
			}
		}
	}
	else if (!shader_parameter && template_parameter)
	{
		real scale = template_parameter->bitmap_scale;

		if (fabs(scale) < k_real_epsilon)
		{
			scale = 1.0f;
		}

		bitmap_transform->n[_shader_bitmap_transform_type_scale_x] = scale;
		bitmap_transform->n[_shader_bitmap_transform_type_scale_y] = scale;
		bitmap_transform->n[_shader_bitmap_transform_type_scale_z] = scale;
	}
}

bool c_shader_postprocess_builder_new::animation_property_allowed(long animation_property_type, s_shader_template_parameter const *shader_template_parameter) const
{
	static word animation_property_flags[k_number_of_shader_animation_property_types] =
	{
		FLAG(_shader_template_bitmap_animation_scale_uniform_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_scale_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_translation_bit),
		FLAG(_shader_template_bitmap_animation_rotation_bit),
		0,
		0,
		0,
		0,
		0,
		FLAG(_shader_template_bitmap_animation_index_bit)
	};
	bool allowed = true;

	match_assert(THIS_FILE, 8538, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);
	match_assert(THIS_FILE, 8539, shader_template_parameter!=NULL);

	switch (shader_template_parameter->type)
	{
	case _shader_parameter_type_bitmap:
		allowed = TEST_MASK(shader_template_parameter->bitmap_animation_flags, animation_property_flags[animation_property_type]);
		break;
	case _shader_parameter_type_value:
	case _shader_parameter_type_color:
		allowed = true;
		break;
	default:
		match_unreachable(THIS_FILE, 8553);
	}

	return allowed;
}

long c_shader_postprocess_builder_new::get_bitmap_transform_type(long animation_property_type) const
{
	static long bitmap_transform_types[k_number_of_shader_animation_property_types] =
	{
		_shader_bitmap_transform_type_scale_x,
		_shader_bitmap_transform_type_scale_x,
		_shader_bitmap_transform_type_scale_y,
		_shader_bitmap_transform_type_scale_z,
		_shader_bitmap_transform_type_translation_x,
		_shader_bitmap_transform_type_translation_y,
		_shader_bitmap_transform_type_translation_z,
		_shader_bitmap_transform_type_rotation_angle,
		_shader_bitmap_transform_type_rotation_angle,
		_shader_bitmap_transform_type_rotation_axis_x,
		_shader_bitmap_transform_type_rotation_axis_y,
		NONE,
		NONE,
		_shader_bitmap_transform_type_bitmap_index
	};

	match_assert(THIS_FILE, 8580, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);

	return bitmap_transform_types[animation_property_type];
}

real c_shader_postprocess_builder_new::get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const
{
	real value = 0.0f;

	if (TEST_MASK(FLAG(bitmap_transform_type), FLAG_RANGE(_shader_bitmap_transform_type_bitmap_index, _shader_bitmap_transform_type_scale_z)))
	{
		if (template_parameter)
		{
			value = template_parameter->bitmap_scale;

			if (fabs(value) < k_real_epsilon)
			{
				value = 1.0f;
			}
		}
		else
		{
			value = 1.0f;
		}
	}

	return value;
}

bool c_shader_postprocess_builder_new::parameter_is_dynamic(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter) const
{
	bool result = false;

	if (template_parameter && shader_parameter)
	{
		if (template_parameter->type != _shader_parameter_type_bitmap)
		{
			if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit) && shader_parameter->animation_properties.count > 0)
			{
				s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, 0, s_shader_animation_property);

				result = !animation_property->function.is_constant();
			}
		}
		else
		{
			if (TEST_FLAG(template_parameter->flags, _shader_template_parameter_animated_bit))
			{
				for (long property_index = 0; property_index < shader_parameter->animation_properties.count; property_index++)
				{
					s_shader_animation_property const *animation_property = TAG_BLOCK_GET_ELEMENT(&shader_parameter->animation_properties, property_index, s_shader_animation_property);

					if (animation_property_allowed(animation_property->type, template_parameter) &&
						animation_property->type != _shader_animation_type_bitmap_index &&
						!animation_property->function.is_constant())
					{
						result = true;
						break;
					}
				}
			}
		}
	}

	return result;
}

/* Nothing calls it and no map names it. That it is a method with three parameters which stands between add_vertex_constant and build_extern_list is
	inferred from the Vista build of August 2007; its name is that of the method at the same place in c_shader_postprocess_builder. */
void c_shader_postprocess_builder_new::add_bitmap_transform(char parameter_index, byte bitmap_transform_index, real value)
{
}

string_id c_shader_postprocess_builder_new::get_property_parameter_name(s_shader_template_definition const *shader_template, long property_type) const
{
	for (long property_index = 0; property_index < shader_template->properties.count; property_index++)
	{
		s_shader_template_property const *property = TAG_BLOCK_GET_ELEMENT(&shader_template->properties, property_index, s_shader_template_property);

		if (property->type == property_type)
		{
			return property->parameter_name;
		}
	}

	return (string_id)0;
}

/* The search for an overlay that is there already was never written or taken out. The class, the parameters and the callers of these two are inferred from
	the Vista build of August 2007, the names from what add_overlay and add_constant_overlay do with the result. */
long c_shader_postprocess_builder_new::find_overlay(s_shader_postprocess_definition_new const *shader, c_function_definition const *function, string_id input_name, string_id range_name, real time_period) const
{
	return NONE;
}

long c_shader_postprocess_builder_new::find_constant_overlay(s_shader_postprocess_definition_new const *shader, real value) const
{
	return NONE;
}

void c_shader_postprocess_builder_new::add_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, s_shader_animation_property const *animation_property) const
{
	long overlay_index = find_overlay(shader, &animation_property->function, animation_property->input_name, animation_property->range_name, animation_property->time_period);
	long transform_type = get_bitmap_transform_type(animation_property->type);
	s_shader_postprocess_overlay_reference *reference;

	if (overlay_index == NONE)
	{
		overlay_index = tag_block_add_element(&shader->overlays);

		s_shader_postprocess_overlay_new *overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.duplicate(&animation_property->function);
		overlay->input_name = animation_property->input_name;
		overlay->range_name = animation_property->range_name;
		overlay->time_period = fabs(animation_property->time_period) < k_real_epsilon ? 1.0f : animation_property->time_period;
	}

	reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = (short)transform_type;

	if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
	{
		reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
		reference->overlay_index = (short)overlay_index;
		reference->type = _shader_bitmap_transform_type_scale_y;

		reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
		reference->overlay_index = (short)overlay_index;
		reference->type = _shader_bitmap_transform_type_scale_z;
	}
}

void c_shader_postprocess_builder_new::add_constant_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, short type, real value) const
{
	long overlay_index = find_constant_overlay(shader, value);
	s_shader_postprocess_overlay_reference *reference;

	if (overlay_index == NONE)
	{
		overlay_index = tag_block_add_element(&shader->overlays);

		s_shader_postprocess_overlay_new *overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.set_function_type(c_function_definition::_function_type_constant);
		overlay->function.set_ranged(false);
		overlay->function.set_clamp_range_min(value);
		overlay->function.set_clamp_range_max(value);
		overlay->input_name = (string_id)0;
		overlay->range_name = (string_id)0;
		overlay->time_period = 1.0f;
	}

	reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = type;
}

void c_shader_postprocess_builder_new::add_constant_value_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, real value) const
{
	long overlay_index = find_constant_overlay(shader, value);
	s_shader_postprocess_overlay_reference *reference;

	if (overlay_index == NONE)
	{
		overlay_index = tag_block_add_element(&shader->overlays);

		s_shader_postprocess_overlay_new *overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.set_function_type(c_function_definition::_function_type_constant);
		overlay->function.set_ranged(false);
		overlay->function.set_clamp_range_min(value);
		overlay->function.set_clamp_range_max(value);
		overlay->input_name = (string_id)0;
		overlay->range_name = (string_id)0;
		overlay->time_period = 1.0f;
	}

	reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = 0;
}

void c_shader_postprocess_builder_new::add_constant_color_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, unsigned long color) const
{
	long overlay_index = tag_block_add_element(&shader->overlays);
	s_shader_postprocess_overlay_new *overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);
	s_shader_postprocess_overlay_reference *reference;

	overlay->function.set_function_type(c_function_definition::_function_type_constant);
	overlay->function.set_ranged(false);
	overlay->function.set_color_graph_type(c_function_definition::_function_color_graph_type_one_color);
	overlay->function.set_color(0, color);
	overlay->input_name = (string_id)0;
	overlay->range_name = (string_id)0;
	overlay->time_period = 1.0f;

	reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = 0;
}

void c_shader_postprocess_builder_new::add_render_state(byte state_index, unsigned long value)
{
	s_render_state *render_state;

	match_assert(THIS_FILE, 8619, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 8620, m_pass_postprocess_implementation!=NULL);

	render_state = tag_block_index_add_element<s_render_state>(&m_pass_postprocess_definition->render_states, m_pass_postprocess_implementation->render_states);

	if (render_state)
	{
		render_state->state_index = state_index;
		render_state->value = value;
	}
}

void c_shader_postprocess_builder_new::add_texture_stage_state(word stage_index, byte state_index, unsigned long value)
{
	s_texture_stage_state *texture_stage_state;

	/* the states of a texture are one structure now */
	match_vassert(THIS_FILE, 8677, FALSE, "0");
	match_assert(THIS_FILE, 8678, stage_index<4);
	match_assert(THIS_FILE, 8679, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 8680, m_pass_postprocess_implementation!=NULL);

	texture_stage_state = tag_block_index_add_element<s_texture_stage_state>(&m_pass_postprocess_definition->texture_states, m_pass_postprocess_implementation->texture_states);

	if (texture_stage_state)
	{
		texture_stage_state->stage_index = (byte)stage_index;
		texture_stage_state->state_index = state_index;
		texture_stage_state->value = value;
	}
}

void c_shader_postprocess_builder_new::add_render_state_parameter(word constant, string_id parameter_name)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);

	if (parameter)
	{
		if (parameter->source_extern != 0)
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->render_state_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			extern_reference->render_state.extern_index = (byte)extern_index;
			extern_reference->render_state.render_state = constant;
			extern_reference->render_state.parameter_type = (byte)parameter->type;

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_value_externs, extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_color_externs, extern_index, true);
			}
		}
		else
		{
			s_shader_pass_postprocess_constant_info_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->render_state_info);

			new_constant->parameter_name = parameter_name;
			new_constant->info.render_state.render_state = constant;
			new_constant->info.render_state.parameter_type = (byte)parameter->type;
		}
	}
	else
	{
		error(_error_silent, "ERROR: parameter '%s' doesn't exist in tag '%s'", string_id_get_string_const(parameter_name), m_name);
	}
}

void c_shader_postprocess_builder_new::add_texture_state_parameter(byte stage_index, word constant, string_id parameter_name)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);

	if (parameter)
	{
		if (parameter->source_extern != 0)
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->texture_state_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			extern_reference->texture_state.extern_index = (byte)extern_index;
			extern_reference->texture_state.texture_state = constant;
			extern_reference->texture_state.texture_stage_index = stage_index;
			extern_reference->texture_state.parameter_type = (byte)parameter->type;

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_value_externs, extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_color_externs, extern_index, true);
			}
		}
		else
		{
			s_shader_pass_postprocess_constant_info_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->texture_state_info);

			new_constant->parameter_name = parameter_name;
			new_constant->info.texture_state.texture_state = constant;
			new_constant->info.texture_state.texture_stage_index = stage_index;
			new_constant->info.texture_state.parameter_type = (byte)parameter->type;
		}
	}
	else
	{
		error(_error_silent, "ERROR: parameter '%s' doesn't exist in tag '%s'", string_id_get_string_const(parameter_name), m_name);
	}
}

void c_shader_postprocess_builder_new::add_texture(word stage_index, char parameter_index, short extern_index)
{
	s_shader_pass_postprocess_texture_new *texture;

	match_assert(THIS_FILE, 8741, stage_index<4);
	match_assert(THIS_FILE, 8742, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 8743, m_pass_postprocess_implementation!=NULL);

	texture = tag_block_index_add_element<s_shader_pass_postprocess_texture_new>(&m_pass_postprocess_definition->textures, m_pass_postprocess_implementation->textures);

	if (texture)
	{
		texture->texture_stage_index = (byte)stage_index;
		texture->bitmap_parameter_index = parameter_index;
		texture->texture_extern_index = (char)extern_index;
		texture->flags = 0;

		if (extern_index != _shader_texture_extern_none && m_pass_postprocess_implementation)
		{
			BIT_VECTOR_SET_FLAG(&m_pass_postprocess_implementation->required_texture_externs, extern_index, true);
		}
	}
}

bool c_shader_postprocess_builder_new::add_pixel_constant(string_id parameter_name, s_shader_constant_info const *constant)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);
	bool success = parameter != NULL;

	if (success)
	{
		if (parameter->source_extern == 0)
		{
			s_shader_pass_postprocess_constant_info_new *new_ps_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->ps_constant_info);
			bool found = false;

			new_ps_constant->parameter_name = parameter_name;
			new_ps_constant->info = *constant;

			for (long constant_index = 0; constant_index < m_pass_postprocess_implementation->ps_constants.count && !found; constant_index++)
			{
				s_shader_pass_postprocess_constant_new const *old_constant = m_pass_postprocess_definition->get_constant(m_pass_postprocess_implementation->ps_constants.start_index + constant_index);

				found = old_constant->parameter_name == parameter_name &&
					old_constant->component_mask == constant->pixel_constant.component_mask &&
					old_constant->function_index == constant->pixel_constant.value_function;
			}

			if (!found)
			{
				s_shader_pass_postprocess_constant_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_new>(&m_pass_postprocess_definition->constants, m_pass_postprocess_implementation->ps_constants);

				new_constant->parameter_name = parameter_name;
				new_constant->component_mask = constant->pixel_constant.component_mask;
				new_constant->function_index = constant->pixel_constant.value_function;
				new_constant->scale_by_texture_stage = 0;
			}
		}
		else
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->pixel_constant_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_value_externs, extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_color_externs, extern_index, true);
			}

			extern_reference->pixel_constant.extern_index = (byte)extern_index;
			*(s_shader_constant_info *)extern_reference = *constant;
		}
	}

	return success;
}

bool c_shader_postprocess_builder_new::add_vertex_constant(string_id parameter_name, s_shader_constant_info const *constant)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);
	bool success = parameter != NULL;

	if (success)
	{
		if (parameter->source_extern == 0 && constant->vertex_constant.texture_stage_index == 0)
		{
			bool found = false;
			s_shader_pass_postprocess_constant_info_new *new_vs_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->vs_constant_info);

			new_vs_constant->parameter_name = parameter_name;
			*(word *)&new_vs_constant->info = *(word const *)constant;

			for (long constant_index = 0; constant_index < m_pass_postprocess_implementation->vs_constants.count && !found; constant_index++)
			{
				s_shader_pass_postprocess_constant_new const *old_constant = m_pass_postprocess_definition->get_constant(m_pass_postprocess_implementation->vs_constants.start_index + constant_index);

				found = old_constant->parameter_name == parameter_name &&
					old_constant->component_mask == constant->vertex_constant.component_mask &&
					old_constant->scale_by_texture_stage == constant->vertex_constant.texture_stage_index;
			}

			if (!found)
			{
				s_shader_pass_postprocess_constant_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_new>(&m_pass_postprocess_definition->constants, m_pass_postprocess_implementation->vs_constants);

				new_constant->parameter_name = parameter_name;
				new_constant->component_mask = constant->vertex_constant.component_mask;
				new_constant->function_index = 0;
				new_constant->scale_by_texture_stage = constant->vertex_constant.texture_stage_index;
			}
		}
		else
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->vertex_constant_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_value_externs, extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(m_pass_postprocess_implementation->required_color_externs, extern_index, true);
			}

			extern_reference->vertex_constant.extern_index = (byte)extern_index;
			*(word *)extern_reference = *(word const *)constant;
		}
	}

	return success;
}

void c_shader_postprocess_builder_new::build_extern_list(array_template<s_shader_pass_parameter> const *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const
{
	match_assert(THIS_FILE, 8897, output_list!=NULL);
	match_assert(THIS_FILE, 8898, required_externs!=NULL);

	tag_block_resize(output_list, 0);
	*required_externs = 0;

	for (long parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		s_shader_pass_parameter const *parameter = parameters->get_element(parameter_index);

		if (parameter->source_extern != 0 && get_extern_type(parameter->source_extern) == extern_type)
		{
			word extern_index = get_remapped_extern_index(parameter->source_extern);

			if (tag_block_add_element(output_list) != NONE)
			{
				BIT_VECTOR_SET_FLAG(required_externs, extern_index, true);
			}
		}
	}
}

s_shader_postprocess_implementation_new *c_shader_postprocess_builder_new::get_implementation(s_shader_postprocess_definition_new *shader, long level_of_detail, long layer, long pass, long implementation) const
{
	s_shader_postprocess_level_of_detail_new *lod_ptr;
	s_tag_block_index *layer_ptr;
	s_tag_block_index *pass_ptr;
	s_shader_postprocess_implementation_new *implementation_ptr;

	if (level_of_detail >= shader->levels_of_detail.count)
	{
		long old_count = shader->levels_of_detail.count;
		long add_count = level_of_detail - old_count + 1;
		tag_block_resize(&shader->levels_of_detail, level_of_detail + 1);
		s_shader_postprocess_level_of_detail_new *new_levels_of_detail = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, old_count, s_shader_postprocess_level_of_detail_new);
		csmemset(new_levels_of_detail, 0, add_count * sizeof(s_shader_postprocess_level_of_detail_new));
		lod_ptr = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, level_of_detail, s_shader_postprocess_level_of_detail_new);
		tag_block_index_new(lod_ptr->layers, shader->layers);
	}
	else
	{
		match_assert(THIS_FILE, 9190, level_of_detail==shader->levels_of_detail.count-1);

		lod_ptr = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, level_of_detail, s_shader_postprocess_level_of_detail_new);
	}

	if (layer >= lod_ptr->layers.count)
	{
		long old_count = shader->layers.count;
		long add_count = layer - lod_ptr->layers.count + 1;
		lod_ptr->layers.count += add_count;
		tag_block_resize(&shader->layers, shader->layers.count + add_count);
		s_tag_block_index *new_layers = TAG_BLOCK_GET_ELEMENT(&shader->layers, old_count, s_tag_block_index);
		csmemset(new_layers, 0, add_count * sizeof(s_tag_block_index));
		layer_ptr = TAG_BLOCK_GET_ELEMENT(&shader->layers, layer + lod_ptr->layers.start_index, s_tag_block_index);
		tag_block_index_new(*layer_ptr, shader->passes);
	}
	else
	{
		match_assert(THIS_FILE, 9210, layer==lod_ptr->layers.count-1);

		layer_ptr = TAG_BLOCK_GET_ELEMENT(&shader->layers, layer + lod_ptr->layers.start_index, s_tag_block_index);
	}

	if (pass >= layer_ptr->count)
	{
		long old_count = shader->passes.count;
		long add_count = pass - layer_ptr->count + 1;
		layer_ptr->count += add_count;
		tag_block_resize(&shader->passes, shader->passes.count + add_count);
		s_tag_block_index *new_passes = TAG_BLOCK_GET_ELEMENT(&shader->passes, old_count, s_tag_block_index);
		csmemset(new_passes, 0, add_count * sizeof(s_tag_block_index));
		pass_ptr = TAG_BLOCK_GET_ELEMENT(&shader->passes, pass + layer_ptr->start_index, s_tag_block_index);
		tag_block_index_new(*pass_ptr, shader->implementations);
	}
	else
	{
		match_assert(THIS_FILE, 9230, pass==layer_ptr->count-1);

		pass_ptr = TAG_BLOCK_GET_ELEMENT(&shader->passes, pass + layer_ptr->start_index, s_tag_block_index);
	}

	if (implementation >= pass_ptr->count)
	{
		long old_count = shader->implementations.count;
		long add_count = implementation - pass_ptr->count + 1;
		pass_ptr->count += add_count;
		tag_block_resize(&shader->implementations, shader->implementations.count + add_count);
		TAG_BLOCK_GET_ELEMENT(&shader->implementations, old_count, s_shader_postprocess_implementation_new);
		/* the original clears the pass, not the implementations */
		csmemset(pass_ptr, 0, add_count * sizeof(s_shader_postprocess_implementation_new));
		implementation_ptr = TAG_BLOCK_GET_ELEMENT(&shader->implementations, implementation + pass_ptr->start_index, s_shader_postprocess_implementation_new);
		tag_block_index_new(implementation_ptr->bitmap_transforms, shader->animated_parameter_references);
		tag_block_index_new(implementation_ptr->render_states, shader->animated_parameter_references);
		tag_block_index_new(implementation_ptr->texture_states, shader->animated_parameter_references);
		tag_block_index_new(implementation_ptr->pixel_constants, shader->animated_parameter_references);
		tag_block_index_new(implementation_ptr->vertex_constants, shader->animated_parameter_references);
	}
	else
	{
		match_assert(THIS_FILE, 9254, implementation==pass_ptr->count-1);

		implementation_ptr = TAG_BLOCK_GET_ELEMENT(&shader->implementations, implementation + pass_ptr->start_index, s_shader_postprocess_implementation_new);
	}

	SET_FLAG(lod_ptr->available_layer_flags, layer, true);

	return implementation_ptr;
}

s_shader_pass_parameter *c_shader_postprocess_builder_new::get_pass_parameter(string_id name)
{
	short parameter_index = find_pass_parameter(name);

	return parameter_index != NONE ? m_shader_pass_parameters.get_element(parameter_index) : NULL;
}

short c_shader_postprocess_builder_new::find_parameter(array_template<s_shader_pass_parameter> const *parameters, string_id name) const
{
	for (short parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		if (parameters->get_element(parameter_index)->name == name)
		{
			return parameter_index;
		}
	}

	return NONE;
}

short c_shader_postprocess_builder_new::find_pass_parameter(string_id name) const
{
	return find_parameter(&m_shader_pass_parameters, name);
}

short c_shader_postprocess_builder_new::find_bitmap_parameter(string_id name) const
{
	return find_parameter(&m_bitmap_parameters, name);
}

short c_shader_postprocess_builder_new::find_parameter(array_template<s_shader_pass_parameter> const *parameters, char const *name) const
{
	for (short parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		if (strcmp(string_id_get_string_const(parameters->get_element(parameter_index)->name), name) == 0)
		{
			return parameter_index;
		}
	}

	return NONE;
}

short c_shader_postprocess_builder_new::find_pass_parameter(char const *name) const
{
	return find_parameter(&m_shader_pass_parameters, name);
}

s_shader_parameter const *c_shader_postprocess_builder_new::get_shader_parameter(string_id name) const
{
	for (long parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
	{
		if (m_shader_parameters.get_element(parameter_index)->name == name)
		{
			return m_shader_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_parameter const *c_shader_postprocess_builder_new::get_shader_parameter(string_id name, long type) const
{
	for (long parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
	{
		if (m_shader_parameters.get_element(parameter_index)->name == name && m_shader_parameters.get_element(parameter_index)->type == type)
		{
			return m_shader_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_template_parameter const *c_shader_postprocess_builder_new::get_template_parameter(string_id name) const
{
	for (long parameter_index = 0; parameter_index < m_shader_template_parameters.size(); parameter_index++)
	{
		if (m_shader_template_parameters.get_element(parameter_index)->name == name)
		{
			return m_shader_template_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

s_shader_template_parameter const *c_shader_postprocess_builder_new::get_template_parameter(string_id name, long type) const
{
	for (long parameter_index = 0; parameter_index < m_shader_template_parameters.size(); parameter_index++)
	{
		if (m_shader_template_parameters.get_element(parameter_index)->name == name && m_shader_template_parameters.get_element(parameter_index)->type == type)
		{
			return m_shader_template_parameters.get_element(parameter_index);
		}
	}

	return NULL;
}

long c_shader_postprocess_builder_new::find_template_parameter(string_id name) const
{
	for (long parameter_index = 0; parameter_index < m_shader_template_parameters.size(); parameter_index++)
	{
		if (m_shader_template_parameters.get_element(parameter_index)->name == name)
		{
			return parameter_index;
		}
	}

	return NONE;
}

long c_shader_postprocess_builder_new::find_bitmap(string_id name) const
{
	for (long bitmap_index = 0; bitmap_index < m_bitmaps.size(); bitmap_index++)
	{
		if (m_bitmaps.get_element(bitmap_index)->parameter_name == name)
		{
			return bitmap_index;
		}
	}

	return NONE;
}

long c_shader_postprocess_builder_new::find_constant(array_template<s_shader_pass_postprocess_constant_new> const *constants, string_id parameter_name, long component_mask, long function_index, long scale_by_texture_stage) const
{
	for (long constant_index = 0; constant_index < constants->size(); constant_index++)
	{
		s_shader_pass_postprocess_constant_new const *constant = constants->get_element(constant_index);

		if (constant->parameter_name == parameter_name &&
			constant->component_mask == component_mask &&
			constant->function_index == function_index &&
			constant->scale_by_texture_stage == scale_by_texture_stage)
		{
			return constant_index;
		}
	}

	return NONE;
}

long c_shader_postprocess_builder_new::find_pixel_constant(string_id parameter_name, long component_mask, long function_index) const
{
	return find_constant(&m_pixel_constants, parameter_name, component_mask, function_index, 0);
}

long c_shader_postprocess_builder_new::find_vertex_constant(string_id parameter_name, long component_mask, long scale_by_texture_stage) const
{
	return find_constant(&m_vertex_constants, parameter_name, component_mask, 0, scale_by_texture_stage);
}

long c_shader_postprocess_builder_new::find_animated_parameter(string_id name) const
{
	long result = NONE;

	for (long parameter_index = 0; parameter_index < m_animated_parameters.size(); parameter_index++)
	{
		if (*m_animated_parameters.get_element(parameter_index) == name)
		{
			result = parameter_index;
			break;
		}
	}

	return result;
}

long c_shader_postprocess_builder_new::find_or_add_animated_parameter(string_id name)
{
	long parameter_index = find_animated_parameter(name);

	if (parameter_index == NONE)
	{
		parameter_index = m_animated_parameters.size();
		m_animated_parameters.add_element(&name);
	}

	return parameter_index;
}

bool c_shader_postprocess_builder_new::extern_is_dynamic(word extern_index) const
{
	match_assert(THIS_FILE, 9310, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 9311, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 9312, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].dynamic == true;
}

bool c_shader_postprocess_builder_new::extern_depends_on_shader(word extern_index) const
{
	match_assert(THIS_FILE, 9320, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 9321, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 9322, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return TEST_FLAG(g_extern_remapping[extern_index].dependency_flags, _shader_extern_dependency_shader);
}

word c_shader_postprocess_builder_new::get_extern_type(word extern_index) const
{
	match_assert(THIS_FILE, 9330, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 9331, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 9332, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].parameter_type;
}

word c_shader_postprocess_builder_new::get_remapped_extern_index(word extern_index) const
{
	match_assert(THIS_FILE, 9340, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 9341, g_extern_remapping[extern_index].global_extern_index==extern_index);

	return g_extern_remapping[extern_index].remapped_extern_index;
}

/* ---------- */

bool shader_postprocess(long shader_index, tag_block const *shader_parameters, long shader_template_index, tag_block const *postprocess_properties, tag_block *postprocess_definition)
{
	bool success = false;

	if (shader_template_index != NONE)
	{
		c_shader_postprocess_builder_new compiler;
		s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);
		s_shader_postprocess_definition_new *shader;

		tag_block_resize(postprocess_definition, 0);
		tag_block_resize(postprocess_definition, 1);
		shader = TAG_BLOCK_GET_ELEMENT(postprocess_definition, 0, s_shader_postprocess_definition_new);
		shader->shader_template_index = shader_template_index;

		compiler.initialize(NULL, NULL, shader_parameters, shader_template);
		success = compiler.build_shader(shader, shader_template, tag_get_name(shader_index));
		tag_block_resize(&shader->old_levels_of_detail, 0);

		if (!success)
		{
			error(_error_category_shaders, _error_silent, "ERROR: shader '%s' failed to postprocess", tag_get_name(shader_index));
			tag_block_resize(postprocess_definition, 0);
		}
	}

	return success;
}

bool shader_template_postprocess(long shader_template_index)
{
	bool success = false;

	if (shader_template_index != NONE)
	{
		c_shader_postprocess_builder_new compiler;
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader_template_index);

		compiler.initialize(NULL, NULL, NULL, shader_template);
		success = compiler.build_template(shader_template, tag_get_name(shader_template_index));

		if (!success)
		{
			error(_error_category_shaders, _error_silent, "ERROR: shader template '%s' failed to postprocess", tag_get_name(shader_template_index));
			tag_block_resize(&shader_template->postprocess_definition, 0);
		}
	}

	return success;
}

bool shader_pass_postprocess(long shader_pass_index)
{
	bool success = true;

	if (shader_pass_index != NONE)
	{
		s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, shader_pass_index);
		c_shader_postprocess_builder_new compiler;

		tag_block_resize(&shader_pass->postprocess_definition, 0);
		tag_block_resize(&shader_pass->postprocess_definition, 1);

		compiler.initialize(shader_pass, &shader_pass->parameters, NULL, NULL);
		success = compiler.build_pass(tag_get_name(shader_pass_index));

		if (!success)
		{
			error(_error_category_shaders, _error_silent, "ERROR: shader pass '%s' failed to postprocess", tag_get_name(shader_pass_index));
			tag_block_resize(&shader_pass->postprocess_definition, 0);
		}
	}

	return success;
}

#endif // TAG_BUILD
