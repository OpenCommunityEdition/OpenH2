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
#include "rasterizer/dx9/d3dx9_interfaces.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "render/render_layers.h"
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#include "shaders/shader_postprocess.h"
#include "shaders/shaders.h"
#include "shaders/xbox_shader_states.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\shaders\\shader_postprocess_definitions.cpp"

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

	k_max_texture_stages = 8,

	k_maximum_pixel_shader_case_externs = 6,
	k_maximum_pixel_shader_defines = 16,
	k_maximum_pixel_shaders_per_implementation = 100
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

/* A #case of a pixel shader: a value for each of the externs that select it. */
struct s_pixel_shader_case
{
	byte values[k_maximum_pixel_shader_case_externs];
	byte shader_index;
};

struct s_pixel_shader_constant_function
{
	char const *name;
	long value_function;
};

/* as in d3dx9shader.h */
struct D3DXMACRO
{
	char const *Name;
	char const *Definition;
};

struct s_pixel_shader_version
{
	char const *profile;
	D3DXMACRO defines[2];
	unsigned long flags;
};

struct s_shader_postprocess_bitmap_parameter
{
	string_id parameter_name;
	long bitmap_group_index;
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
	void build_overlays(s_shader_postprocess_definition_new *shader) const;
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
	bool build_pixel_shaders(void);
	bool read_pixel_shader_constants(char **code);
	bool read_pixel_shader_case(char **code, s_pixel_shader_case *pixel_shader_case);
	bool compile_pixel_shader(long shader_index, char const *code);
	void evaluate_constant(s_shader_pass_postprocess_constant_new const *constant, real_vector4d *result) const;
	void evaluate_bitmap(s_shader_postprocess_bitmap_parameter const &parameter, s_shader_postprocess_bitmap_new *bitmap) const;
	real evaluate_value(string_id name) const;
	void evaluate_color(string_id name, real_rgb_color *color) const;
	void evaluate_bitmap_transform(string_id name, s_shader_bitmap_transform *bitmap_transform) const;

	bool animation_property_allowed(long animation_property_type, s_shader_template_parameter const *shader_template_parameter) const;
	long get_bitmap_transform_type(long animation_property_type) const;
	real get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const;
	bool parameter_is_dynamic(s_shader_parameter const *shader_parameter, s_shader_template_parameter const *template_parameter) const;
	string_id get_property_parameter_name(s_shader_template_definition const *shader_template, long property_type) const;

	void add_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, s_shader_animation_property const *animation_property) const;
	void add_constant_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, long type, real value) const;
	void add_constant_value_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, real value) const;
	void add_constant_color_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, unsigned long color) const;
	void add_render_state(byte state_index, unsigned long value);
	void add_texture_stage_state(word stage_index, byte state_index, unsigned long value);
	void add_render_state_parameter(word constant, string_id parameter_name);
	void add_texture_state_parameter(word stage_index, word constant, string_id parameter_name);
	void add_texture(word stage_index, short parameter_index, short extern_index);
	bool add_pixel_constant(string_id parameter_name, s_pixel_shader_constant_info const *constant);
	bool add_vertex_constant(string_id parameter_name, s_vertex_shader_constant_info const *constant);
	void add_bitmap_transform(char parameter_index, byte bitmap_transform_index, real value);
	void build_extern_list(array_template<s_shader_pass_parameter> *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const;
	s_shader_postprocess_implementation_new *get_implementation(s_shader_postprocess_definition_new *shader, long level_of_detail, long layer, long pass, long implementation) const;

	s_shader_pass_parameter const *get_pass_parameter(string_id name) const;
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
	long find_constant(array_template<s_shader_pass_postprocess_constant_new> *constants, string_id parameter_name, long component_mask, long function_index, long scale_by_texture_stage);
	long find_pixel_constant(string_id parameter_name, long component_mask, long function_index);
	long find_vertex_constant(string_id parameter_name, long component_mask, long scale_by_texture_stage);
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
	long m_pixel_shader_case_extern_count;
	short m_pixel_shader_case_externs[k_maximum_pixel_shader_case_externs];
};

#endif // TAG_BUILD

#ifdef TAG_BUILD

/* ---------- prototypes */

void create_tag_reference(tag_reference *reference);

static void get_pixel_shader_file_name(char *file_name, long maximum_length, char const *tag_name, long implementation_index, char const *extension);
static bool read_integer(char **string, long *result);
static unsigned long real_to_render_state(real value);
static bool string_begins_with(char const *string, char const *prefix);
static void trim_trailing_white_space(char *string);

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
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_POINT, D3DTEXF_POINT, D3DTEXF_NONE },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ true, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ true, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_BORDER, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, NONE, NONE, NONE, NONE },
	{ false, NONE, NONE, NONE, NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ false, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_NONE },
	{ true, NONE, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR },
	{ false, NONE, NONE, NONE, NONE }
};

/* the functions of a #const line */
static s_pixel_shader_constant_function k_pixel_shader_constant_functions[] =
{
	{ "IDENTITY", 0 },
	{ "INVERT", 1 },
	{ "COS", 2 },
	{ "COSINV", 3 },
	{ "SIN", 4 },
	{ "SININV", 5 },
	{ NULL, NONE }
};

static s_pixel_shader_version k_pixel_shader_versions[k_pixel_shader_version_count] =
{
	{ "ps_2_0", { { NULL, NULL }, { NULL, NULL } }, 0 },
	{ "ps_2_0", { { "ZPRIME", "1" }, { NULL, NULL } }, 0 },
	{ "ps_3_0", { { "MRT", "1" }, { NULL, NULL } }, 0 }
};

/* for a shader that does not compile with the first ones; they are the same */
static s_pixel_shader_version k_pixel_shader_fallback_versions[k_pixel_shader_version_count] =
{
	{ "ps_2_0", { { NULL, NULL }, { NULL, NULL } }, 0 },
	{ "ps_2_0", { { "ZPRIME", "1" }, { NULL, NULL } }, 0 },
	{ "ps_3_0", { { "MRT", "1" }, { NULL, NULL } }, 0 }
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
	k_max_ps_code_size = 32768,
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

static TAG_DATA_DEFINITION(shader_postprocess_compiled_pixel_shader_data, 0, 0, k_max_ps_code_size, NULL, NULL);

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

TAG_BLOCK(pixel_shader_extern_map_block, 6, sizeof(s_pixel_shader_extern_map), NULL, NULL, NULL)
{
	{ _field_char_integer, "switch extern" },
	{ _field_char_integer, "case scale" },
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_index_block, 100, sizeof(s_pixel_shader_index), NULL, NULL, NULL)
{
	{ _field_char_integer, "pixel shader index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(pixel_shader_fragment_block, k_number_of_pixel_shader_fragments, sizeof(s_pixel_shader_fragment), NULL, NULL, NULL)
{
	{ _field_char_integer, "switch parameter index" },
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

/* The render states that are not written into each pass. */
static s_render_state g_default_render_states[] =
{
	{ D3DRS_ZENABLE, D3DZB_TRUE },
	{ D3DRS_ZFUNC, D3DCMP_LESSEQUAL },
	{ D3DRS_DEPTHBIAS, 0 },
	{ D3DRS_ALPHATESTENABLE, false },
	{ D3DRS_ALPHAREF, 0 },
	{ D3DRS_CULLMODE, D3DCULL_CW }
};

TAG_BLOCK(shader_postprocess_pixel_shader_constant_defaults, 32, sizeof(s_pixel_shader_constant_defaults), NULL, NULL, NULL)
{
	{ _field_long_integer, "defaults" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_pixel_shader, 100, sizeof(s_pixel_shader), NULL, NULL, NULL)
{
	{ _field_long_integer, "pixel shader handle (runtime)" },
	{ _field_long_integer, "pixel shader handle (runtime)" },
	{ _field_long_integer, "pixel shader handle (runtime)" },
	{ _field_block, "constant register defaults", &shader_postprocess_pixel_shader_constant_defaults },
	{ _field_data, "compiled shader", &shader_postprocess_compiled_pixel_shader_data },
	{ _field_data, "compiled shader", &shader_postprocess_compiled_pixel_shader_data },
	{ _field_data, "compiled shader", &shader_postprocess_compiled_pixel_shader_data },
	FIELD_TERMINATOR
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
	{ _field_block, "pixel shader", &shader_postprocess_pixel_shader },
	{ _field_block, "pixel shader switch extern map", &pixel_shader_extern_map_block },
	{ _field_block, "pixel shader index block", &pixel_shader_index_block },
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
	match_assert(THIS_FILE, 2728, block.count<(1<<k_tag_block_index_start_bits)-1);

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

		match_assert(THIS_FILE, 349, block_index_ref.count<(1<<k_tag_block_index_count_bits)-1);

		block_index_ref.count++;
	}

	return element;
}

/* the bits of the number, as SetRenderState takes it */
static unsigned long real_to_render_state(real value)
{
	return *(unsigned long *)&value;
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
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 287, bitset_lookup[remapping->parameter_type][extern_dependancy_index]), remapping->remapped_extern_index, true);
			}
		}

		if (remapping->vector && remapping->parameter_type == _shader_extern_type_color)
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 293, k_vector_colors), remapping->remapped_extern_index, true);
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

		match_assert(THIS_FILE, 316, particle_def);
		postprocess = particle_def->get_postprocess_definition();
		break;
	}
	default:
		match_unreachable(THIS_FILE, 322);
	}

	return postprocess;
}

#ifdef TAG_BUILD

/* ---------- c_shader_postprocess_builder_new */

c_shader_postprocess_builder_new::c_shader_postprocess_builder_new(void)
{
	m_source_implementation = NULL;
	m_pass_postprocess_definition = NULL;
	m_pass_postprocess_implementation = NULL;
	m_template_postprocess_definition = NULL;
	m_unknown7c = 0;
	m_unknown80 = 0;
	m_pixel_shader_case_extern_count = 0;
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

			evaluate_bitmap(*m_bitmaps.get_element(index), bitmap);
		}

		tag_block_resize(&shader->pixel_constants, 0);
		for (long index = 0; index < m_pixel_constants.size(); index++)
		{
			real_vector4d data = { 0.0f, 0.0f, 0.0f, 0.0f };
			real_argb_color color;
			pixel32 *constant;

			evaluate_constant(m_pixel_constants.get_element(index), &data);
			color.red = data.i;
			color.green = data.j;
			color.blue = data.k;
			color.alpha = data.l;
			color.red = PIN(color.red, 0.0f, 1.0f);
			color.green = PIN(color.green, 0.0f, 1.0f);
			color.blue = PIN(color.blue, 0.0f, 1.0f);
			color.alpha = PIN(color.alpha, 0.0f, 1.0f);
			constant = tag_block_add<pixel32>(&shader->pixel_constants);
			*constant = real_argb_color_to_pixel32(&color);
		}

		tag_block_resize(&shader->vertex_constants, 0);
		for (long index = 0; index < m_vertex_constants.size(); index++)
		{
			real_vector4d data = { 0.0f, 0.0f, 0.0f, 0.0f };
			real_vector4d *constant;

			evaluate_constant(m_vertex_constants.get_element(index), &data);
			constant = tag_block_add<real_vector4d>(&shader->vertex_constants);
			*constant = data;
		}

		build_shader_levels_of_detail(shader, shader_template);

		if (m_animated_parameters.size() > 0)
		{
			build_overlays(shader);

			for (long index = 0; index < shader->animated_parameter_references.count; index++)
			{
				s_shader_postprocess_animated_parameter_reference const *reference = shader->get_parameter_reference(index);

				match_vassert(THIS_FILE, 2671, reference->bitmap.parameter_index>=0 && reference->bitmap.parameter_index<shader->parameters.count, "reference->animated_parameter_index>=0 && reference->animated_parameter_index<shader->parameters.count");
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
				long bitmap_index = find_bitmap(parameter_name);

				bitmap_property->bitmap_index = (short)bitmap_index;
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
		lod->projected_height_percentage = source_lod->projected_diameter / 480.0f;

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

					match_assert(THIS_FILE, 2779, layer->count>=1);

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

						for (long implementation_index = 0; implementation_index < pass_definition->implementations.count && success; implementation_index++)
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

								match_assert(THIS_FILE, 2825, constant_index!=NONE);

								remapping = tag_block_index_add_element<s_shader_template_postprocess_remapping_new>(&m_template_postprocess_definition->remappings, implementation->pixel_constants);
								remapping->info.pixel_constant = constant_info->info.pixel_constant;
								remapping->source_index = (byte)constant_index;
							}

							tag_block_index_new(implementation->vertex_constants, m_template_postprocess_definition->remappings);

							for (long constant_info_index = 0; constant_info_index < pass_implementation->vs_constant_info.count; constant_info_index++)
							{
								s_shader_pass_postprocess_constant_info_new const *constant_info = pass_definition->get_constant_info(pass_implementation->vs_constant_info.start_index + constant_info_index);
								long constant_index = find_vertex_constant(constant_info->parameter_name, constant_info->info.vertex_constant.component_mask, constant_info->info.vertex_constant.texture_stage_index);
								s_shader_template_postprocess_remapping_new *remapping;

								match_assert(THIS_FILE, 2839, constant_index!=NONE);

								remapping = tag_block_index_add_element<s_shader_template_postprocess_remapping_new>(&m_template_postprocess_definition->remappings, implementation->vertex_constants);
								remapping->info.vertex_constant = constant_info->info.vertex_constant;
								remapping->source_index = (byte)constant_index;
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
					match_assert(THIS_FILE, 2870, layers->count>0);
				}
				else
				{
					match_assert(THIS_FILE, 2874, layers->count==0);
				}
			}
			else
			{
				match_assert(THIS_FILE, 2879, !TEST_BIT(lod->available_layer_flags, render_layer_index));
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

	match_assert(THIS_FILE, 2897, m_source_pass_definition!=NULL);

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
	m_pixel_shader_case_extern_count = 0;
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
	match_assert(THIS_FILE, 2977, m_shader_pass_parameters.size()==0);
	match_assert(THIS_FILE, 2978, m_bitmap_parameters.size()==0);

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
	match_assert(THIS_FILE, 3001, m_shader_parameters.size()==0);

	if (shader_parameters)
	{
		for (long parameter_index = 0; parameter_index < shader_parameters->count; parameter_index++)
		{
			s_shader_parameter const *shader_parameter = TAG_BLOCK_GET_ELEMENT(shader_parameters, parameter_index, s_shader_parameter);

			m_shader_parameters.add_element(shader_parameter);
		}
	}

	for (long parameter_index = 0; parameter_index < m_shader_parameters.size(); parameter_index++)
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
	match_assert(THIS_FILE, 3056, m_shader_template_parameters.size()==0);

	if (shader_template)
	{
		for (long category_index = 0; category_index < shader_template->categories.count; category_index++)
		{
			s_shader_template_category const *category = TAG_BLOCK_GET_ELEMENT(&shader_template->categories, category_index, s_shader_template_category);

			for (long parameter_index = 0; parameter_index < category->parameters.count; parameter_index++)
			{
				s_shader_template_parameter const *template_parameter = TAG_BLOCK_GET_ELEMENT(&category->parameters, parameter_index, s_shader_template_parameter);

				m_shader_template_parameters.add_element(template_parameter);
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

				for (long constant_index = 0; constant_index < implementation->ps_constants.count; constant_index++)
				{
					s_shader_pass_postprocess_constant_new const *constant = pass_definition->get_constant(implementation->ps_constants.start_index + constant_index);
					long pixel_constant_index = find_pixel_constant(constant->parameter_name, constant->component_mask, constant->function_index);

					if (pixel_constant_index == NONE)
					{
						m_pixel_constants.add_element(constant);
					}
				}

				for (long constant_index = 0; constant_index < implementation->vs_constants.count; constant_index++)
				{
					s_shader_pass_postprocess_constant_new const *constant = pass_definition->get_constant(implementation->vs_constants.start_index + constant_index);
					long vertex_constant_index = find_vertex_constant(constant->parameter_name, constant->component_mask, constant->scale_by_texture_stage);

					if (vertex_constant_index == NONE)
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
						found |= m_bitmaps.get_element(bitmap_index)->parameter_name == parameter->name;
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
								reference->info.pixel_constant = constant_info->info.pixel_constant;
								reference->parameter_index = (byte)parameter_index;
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
								reference->info.vertex_constant = constant_info->info.vertex_constant;
								reference->parameter_index = (byte)parameter_index;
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
								reference->info.render_state = constant_info->info.render_state;
								reference->parameter_index = (byte)parameter_index;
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
								reference->info.texture_state = constant_info->info.texture_state;
								reference->parameter_index = (byte)parameter_index;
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
								reference->bitmap.transform_index = (byte)index;
								reference->bitmap.parameter_index = (byte)parameter_index;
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

void c_shader_postprocess_builder_new::build_overlays(s_shader_postprocess_definition_new *shader) const
{
	for (long animated_parameter_index = 0; animated_parameter_index < m_animated_parameters.size(); animated_parameter_index++)
	{
		s_shader_parameter const *shader_parameter;
		s_shader_template_parameter const *template_parameter;
		unsigned long bitmap_xforms_applied;
		s_shader_postprocess_animated_parameter *animated_parameter;

		match_assert(THIS_FILE, 3217, shader);
		shader_parameter = get_shader_parameter(*m_animated_parameters.get_element(animated_parameter_index));
		template_parameter = get_template_parameter(*m_animated_parameters.get_element(animated_parameter_index));
		bitmap_xforms_applied = 0;
		animated_parameter = tag_block_add<s_shader_postprocess_animated_parameter>(&shader->parameters);
		match_assert(THIS_FILE, 3225, animated_parameter);
		tag_block_index_new(animated_parameter->overlay_references, shader->overlay_references);

		if (shader_parameter && template_parameter)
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
						match_assert(THIS_FILE, 3242, !TEST_BIT(bitmap_xforms_applied, bitmap_transform_type));

						SET_FLAG(bitmap_xforms_applied, bitmap_transform_type, true);

						if (animation_property->type == _shader_animation_type_bitmap_scale_uniform)
						{
							SET_FLAG(bitmap_xforms_applied, _shader_bitmap_transform_type_scale_y, true);
							SET_FLAG(bitmap_xforms_applied, _shader_bitmap_transform_type_scale_z, true);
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
						add_constant_overlay(shader, &animated_parameter->overlay_references, bitmap_transform_type, get_default_bitmap_transform(template_parameter, bitmap_transform_type));
					}
				}
			}
		}
		else if (template_parameter)
		{
			switch (template_parameter->type)
			{
			case _shader_parameter_type_value:
				add_constant_value_overlay(shader, &animated_parameter->overlay_references, template_parameter->default_value);
				break;
			case _shader_parameter_type_color:
				add_constant_color_overlay(shader, &animated_parameter->overlay_references, real_rgb_color_to_pixel32(&template_parameter->default_color));
				break;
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
			}
		}
	}
}

void c_shader_postprocess_builder_new::initialize_pass_implementation(s_shader_pass_postprocess_implementation_new *implementation) const
{
	tag_block_index_new(implementation->textures, m_pass_postprocess_definition->textures);
	tag_block_index_new(implementation->render_states, m_pass_postprocess_definition->render_states);
	tag_block_index_new(implementation->texture_states, m_pass_postprocess_definition->texture_states);
	csmemset(m_pass_postprocess_implementation->required_color_externs, 0, sizeof(m_pass_postprocess_implementation->required_color_externs));
	csmemset(m_pass_postprocess_implementation->required_value_externs, 0, sizeof(m_pass_postprocess_implementation->required_value_externs));
	csmemset(m_pass_postprocess_implementation->required_switch_externs, 0, sizeof(m_pass_postprocess_implementation->required_switch_externs));
	csmemset(m_pass_postprocess_implementation->required_texture_externs, 0, sizeof(m_pass_postprocess_implementation->required_texture_externs));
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
	static unsigned long cull_modes[k_shader_state_cull_mode_count] =
	{
		D3DCULL_NONE,
		D3DCULL_CW,
		D3DCULL_CCW
	};
	static unsigned long compare_functions[k_shader_state_compare_function_count] =
	{
		D3DCMP_NEVER,
		D3DCMP_LESS,
		D3DCMP_EQUAL,
		D3DCMP_LESSEQUAL,
		D3DCMP_GREATER,
		D3DCMP_NOTEQUAL,
		D3DCMP_GREATEREQUAL,
		D3DCMP_ALWAYS
	};
	static unsigned long blend_functions[k_shader_state_blend_function_count] =
	{
		D3DBLENDOP_ADD,
		D3DBLENDOP_SUBTRACT,
		D3DBLENDOP_REVSUBTRACT,
		D3DBLENDOP_MIN,
		D3DBLENDOP_MAX,
		D3DBLENDOP_ADD,
		D3DBLENDOP_SUBTRACT,
		NONE
	};
	static unsigned long blend_factors[k_shader_state_blend_factor_count] =
	{
		D3DBLEND_ZERO,
		D3DBLEND_ONE,
		D3DBLEND_SRCCOLOR,
		D3DBLEND_INVSRCCOLOR,
		D3DBLEND_SRCALPHA,
		D3DBLEND_INVSRCALPHA,
		D3DBLEND_DESTCOLOR,
		D3DBLEND_INVDESTCOLOR,
		D3DBLEND_DESTALPHA,
		D3DBLEND_INVDESTALPHA,
		D3DBLEND_SRCALPHASAT,
		D3DBLEND_BLENDFACTOR,
		D3DBLEND_INVBLENDFACTOR,
		D3DBLEND_BLENDFACTOR,
		D3DBLEND_INVBLENDFACTOR
	};
	static unsigned long color_write_enable[k_shader_state_channels_count] =
	{
		D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA,
		D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE,
		D3DCOLORWRITEENABLE_ALPHA,
		0
	};
	s_shader_state const *state = &m_source_implementation->state;

	if (state->channels != _shader_state_channels_custom)
	{
		match_assert(THIS_FILE, 3591, state->channels>=0 && state->channels<NUMBEROF(color_write_enable));

		add_render_state(D3DRS_COLORWRITEENABLE, color_write_enable[state->channels]);
	}
	else if (state->channels_state.count > 0)
	{
		s_shader_state_channels_state const *channels_state = TAG_BLOCK_GET_ELEMENT(&state->channels_state, 0, s_shader_state_channels_state);
		unsigned long channels = 0;

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_red_bit))
		{
			channels |= D3DCOLORWRITEENABLE_RED;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_green_bit))
		{
			channels |= D3DCOLORWRITEENABLE_GREEN;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_blue_bit))
		{
			channels |= D3DCOLORWRITEENABLE_BLUE;
		}

		if (TEST_FLAG(channels_state->flags, _shader_state_channel_alpha_bit))
		{
			channels |= D3DCOLORWRITEENABLE_ALPHA;
		}

		add_render_state(D3DRS_COLORWRITEENABLE, channels);
	}
	else
	{
		add_render_state(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
	}

	if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_custom)
	{
		unsigned long src_blend[k_shader_state_alpha_blend_mode_count] =
		{
			D3DBLEND_ONE,
			D3DBLEND_ONE,
			D3DBLEND_DESTCOLOR,
			D3DBLEND_DESTALPHA,
			D3DBLEND_SRCALPHA,
			D3DBLEND_ONE,
			D3DBLEND_SRCALPHA,
			D3DBLEND_ONE
		};
		unsigned long dest_blend[k_shader_state_alpha_blend_mode_count] =
		{
			D3DBLEND_ONE,
			D3DBLEND_ONE,
			D3DBLEND_ZERO,
			D3DBLEND_ONE,
			D3DBLEND_ONE,
			D3DBLEND_INVSRCALPHA,
			D3DBLEND_INVSRCALPHA,
			D3DBLEND_ONE
		};

		if (state->alpha_blend_mode != _shader_state_alpha_blend_mode_disabled)
		{
			add_render_state(D3DRS_ALPHABLENDENABLE, true);
			add_render_state(D3DRS_SRCBLEND, src_blend[state->alpha_blend_mode]);
			add_render_state(D3DRS_DESTBLEND, dest_blend[state->alpha_blend_mode]);
			add_render_state(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		}
		else
		{
			add_render_state(D3DRS_ALPHABLENDENABLE, false);
		}
	}
	else
	{
		if (state->alpha_blend_state.count > 0)
		{
			s_shader_state_alpha_blend_state const *alpha_blend_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_blend_state, 0, s_shader_state_alpha_blend_state);

			if (alpha_blend_state->blend_function != _shader_state_blend_function_logic_op)
			{
				add_render_state(D3DRS_ALPHABLENDENABLE, true);
				add_render_state(D3DRS_SRCBLEND, blend_factors[alpha_blend_state->source_blend_factor]);
				add_render_state(D3DRS_DESTBLEND, blend_factors[alpha_blend_state->destination_blend_factor]);
				add_render_state(D3DRS_BLENDOP, blend_functions[alpha_blend_state->blend_function]);

				/* the original compares the function, not the factor */
				if (alpha_blend_state->blend_function == _shader_state_blend_factor_constant_color || alpha_blend_state->blend_function == _shader_state_blend_factor_inverse_constant_color)
				{
					add_render_state(D3DRS_BLENDFACTOR, alpha_blend_state->blend_color);
				}
				else if (alpha_blend_state->blend_function == _shader_state_blend_factor_constant_alpha || alpha_blend_state->blend_function == _shader_state_blend_factor_inverse_constant_alpha)
				{
					byte alpha = (byte)(alpha_blend_state->blend_color >> 24);

					add_render_state(D3DRS_BLENDFACTOR, D3DCOLOR_ARGB(alpha, alpha, alpha, alpha));
				}

				if (alpha_blend_state->blend_function == _shader_state_blend_function_add_signed || alpha_blend_state->blend_function == _shader_state_blend_function_reverse_subtract_signed)
				{
					error(_error_silent, "### DX9 tag '%s' is using unsupported alpha blend operations", m_name);
				}
			}
			else
			{
				add_render_state(D3DRS_ALPHABLENDENABLE, false);
				add_render_state(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				error(_error_silent, "### DX9 tag '%s' is using D3DRS_LOGICOP", m_name);
			}
		}
		else
		{
			add_render_state(D3DRS_ALPHABLENDENABLE, false);
		}
	}

	if (state->depth_mode != _shader_state_depth_mode_custom)
	{
		bool compare_equal = true;

		switch (state->depth_mode)
		{
		case _shader_state_depth_mode_disabled:
			add_render_state(D3DRS_ZENABLE, D3DZB_FALSE);
			add_render_state(D3DRS_DEPTHBIAS, 0);
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque:
			add_render_state(D3DRS_ZENABLE, D3DZB_TRUE);
			add_render_state(D3DRS_ZFUNC, compare_equal ? D3DCMP_EQUAL : D3DCMP_LESSEQUAL);
			add_render_state(D3DRS_ZWRITEENABLE, false);
			add_render_state(D3DRS_DEPTHBIAS, 0);
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, 0);
			break;
		case _shader_state_depth_mode_default_opaque_write:
			add_render_state(D3DRS_ZENABLE, D3DZB_TRUE);
			add_render_state(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			add_render_state(D3DRS_ZWRITEENABLE, true);
			add_render_state(D3DRS_DEPTHBIAS, 0);
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, 0);
			break;
		case _shader_state_depth_mode_default_transparent:
			add_render_state(D3DRS_ZENABLE, D3DZB_TRUE);
			add_render_state(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			add_render_state(D3DRS_ZWRITEENABLE, false);
			add_render_state(D3DRS_DEPTHBIAS, 0);
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, 0);
			break;
		default:
			match_unreachable(THIS_FILE, 3779);
		}
	}
	else
	{
		if (state->depth_state.count > 0)
		{
			s_shader_state_depth_state const *depth_state = TAG_BLOCK_GET_ELEMENT(&state->depth_state, 0, s_shader_state_depth_state);

			add_render_state(D3DRS_ZENABLE, D3DZB_TRUE);
			add_render_state(D3DRS_ZFUNC, compare_functions[depth_state->compare_function]);
			add_render_state(D3DRS_ZWRITEENABLE, TEST_FLAG(depth_state->flags, _shader_state_depth_write_bit));
			add_render_state(D3DRS_DEPTHBIAS, real_to_render_state(depth_state->z_slope_offset));
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, real_to_render_state(depth_state->z_slope_scale));
		}
		else
		{
			add_render_state(D3DRS_ZENABLE, D3DZB_FALSE);
			add_render_state(D3DRS_DEPTHBIAS, 0);
			add_render_state(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		}
	}

	if (state->alpha_test_state.count > 0)
	{
		s_shader_state_alpha_test_state const *alpha_test_state = TAG_BLOCK_GET_ELEMENT(&state->alpha_test_state, 0, s_shader_state_alpha_test_state);

		add_render_state(D3DRS_ALPHATESTENABLE, TEST_FLAG(alpha_test_state->flags, _shader_state_alpha_test_enabled_bit));
		add_render_state(D3DRS_ALPHAREF, PIN(alpha_test_state->reference, 0, UNSIGNED_CHAR_MAX));
		add_render_state(D3DRS_ALPHAFUNC, compare_functions[alpha_test_state->compare_function]);

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_coverage_bit))
		{
			error(_error_silent, "### DX9: tag '%s' is using alpha_to_coverage", m_name);
		}

		if (TEST_FLAG(alpha_test_state->flags, _shader_state_sample_alpha_to_one_bit))
		{
			error(_error_silent, "### DX9: tag '%s' is using alpha_to_one", m_name);
		}
	}
	else
	{
		add_render_state(D3DRS_ALPHATESTENABLE, false);
	}

	if (state->cull_state.count > 0)
	{
		s_shader_state_cull_state const *cull_state = TAG_BLOCK_GET_ELEMENT(&state->cull_state, 0, s_shader_state_cull_state);

		add_render_state(D3DRS_CULLMODE, cull_modes[cull_state->mode]);

		if (cull_state->front_face == _shader_state_front_face_ccw)
		{
			error(_error_silent, "### DX9 tag '%s' specifies CCW order for front faces", m_name);
		}
	}
	else
	{
		add_render_state(D3DRS_CULLMODE, D3DCULL_CW);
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
		s_shader_pass_texture const *texture;
		s_shader_texture_state const *texture_state;
		s_shader_texture_state_filter_state const *filter_state;
		bool default_anisotropy;
		bool default_mipmap_bias;
		bool default_maximum_mipmap_index;
		long address_mode;
		long mag_filter;
		long min_filter;
		long mip_filter;
		long coordinate_count;
		long index;
		long bitmap_type;

		match_assert(THIS_FILE, 3898, new_texture_state);
		texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		texture_state = &texture->state;
		filter_state = NULL;
		default_anisotropy = false;
		default_mipmap_bias = false;
		default_maximum_mipmap_index = false;
		address_mode = NONE;
		mag_filter = NONE;
		min_filter = NONE;
		mip_filter = NONE;
		coordinate_count = 0;
		bitmap_type = NONE;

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
			bitmap_type = _bitmap_type_2d;
			coordinate_count = 2;
			break;
		case _pixel_shader_texture_mode_3d:
		case _pixel_shader_texture_mode_3d_brdf:
		case _pixel_shader_texture_mode_dot_product_3d:
			bitmap_type = _bitmap_type_3d;
			coordinate_count = 3;
			break;
		case _pixel_shader_texture_mode_cube_map:
		case _pixel_shader_texture_mode_dot_product_cube_map:
		case _pixel_shader_texture_mode_dot_reflect_diffuse:
		case _pixel_shader_texture_mode_dot_reflect_specular:
		case _pixel_shader_texture_mode_dot_reflect_specular_const:
			bitmap_type = _bitmap_type_cube_map;
			coordinate_count = 3;
			address_mode = D3DTADDRESS_CLAMP;
			break;
		case _pixel_shader_texture_mode_passthrough:
		case _pixel_shader_texture_mode_texkill:
		case _pixel_shader_texture_mode_dot_product:
		case _pixel_shader_texture_mode_none:
			bitmap_type = NONE;
			coordinate_count = 0;
			break;
		default:
			match_unreachable(THIS_FILE, 3957);
		}

		default_anisotropy = true;
		default_mipmap_bias = true;
		default_maximum_mipmap_index = true;
		address_mode = k_shader_texture_extern_definitions[texture->source_extern].address_mode;
		min_filter = k_shader_texture_extern_definitions[texture->source_extern].min_filter;
		mag_filter = k_shader_texture_extern_definitions[texture->source_extern].mag_filter;
		mip_filter = k_shader_texture_extern_definitions[texture->source_extern].mip_filter;

		for (index = 0; index < coordinate_count; index++)
		{
			if (texture_state->address_state.count > 0)
			{
				s_shader_texture_state_address_state const *address_state = TAG_BLOCK_GET_ELEMENT(&texture_state->address_state, 0, s_shader_texture_state_address_state);
				long source_address_mode = NONE;
				unsigned long value = NONE;

				switch (index)
				{
				case 0: source_address_mode = address_state->u_address_mode; break;
				case 1: source_address_mode = address_state->v_address_mode; break;
				case 2: source_address_mode = address_state->w_address_mode; break;
				default:
					match_unreachable(THIS_FILE, 3994);
				}

				switch (source_address_mode)
				{
				case _shader_texture_state_address_mode_wrap: value = D3DTADDRESS_WRAP; break;
				case _shader_texture_state_address_mode_mirror: value = D3DTADDRESS_MIRROR; break;
				case _shader_texture_state_address_mode_clamp: value = D3DTADDRESS_CLAMP; break;
				case _shader_texture_state_address_mode_border: value = D3DTADDRESS_BORDER; break;
				case _shader_texture_state_address_mode_clamp_to_edge:
					error(_error_silent, "### DX9 tag '%s' uses clamp-to-edge", m_name);
					value = D3DTADDRESS_CLAMP;
					break;
				default:
					match_unreachable(THIS_FILE, 4020);
				}

				new_texture_state->address[index] = (byte)value;
			}
			else if (texture->source_parameter_name == 0 && texture->source_extern == _shader_texture_extern_none)
			{
				new_texture_state->address[index] = D3DTADDRESS_CLAMP;
			}
			else if (address_mode != NONE)
			{
				new_texture_state->address[index] = (byte)address_mode;
			}
			else
			{
				new_texture_state->address[index] = D3DTADDRESS_WRAP;
			}
		}

		for (index = coordinate_count; index < 3; index++)
		{
			if (texture->source_parameter_name == 0 && texture->source_extern == _shader_texture_extern_none)
			{
				new_texture_state->address[index] = D3DTADDRESS_CLAMP;
			}
			else if (address_mode != NONE)
			{
				new_texture_state->address[index] = (byte)address_mode;
			}
			else
			{
				new_texture_state->address[index] = D3DTADDRESS_WRAP;
			}
		}

		for (index = 0; index < 3; index++)
		{
			long filter = NONE;
			long sampler_state = NONE;
			unsigned long value = NONE;

			switch (index)
			{
			case 0:
				filter = filter_state ? filter_state->mag_filter : _shader_texture_state_filter_none;
				sampler_state = D3DSAMP_MAGFILTER;
				value = mag_filter;
				break;
			case 1:
				filter = filter_state ? filter_state->min_filter : _shader_texture_state_filter_none;
				sampler_state = D3DSAMP_MINFILTER;
				value = min_filter;
				break;
			case 2:
				filter = filter_state ? filter_state->mip_filter : _shader_texture_state_filter_none;
				sampler_state = D3DSAMP_MIPFILTER;
				value = mip_filter;
				break;
			default:
				match_unreachable(THIS_FILE, 4080);
			}

			switch (filter)
			{
			case _shader_texture_state_filter_none:
				if (value == NONE)
				{
					value = D3DTEXF_LINEAR;
				}
				break;
			case _shader_texture_state_filter_point:
				value = D3DTEXF_POINT;
				break;
			case _shader_texture_state_filter_linear:
				value = D3DTEXF_LINEAR;
				break;
			case _shader_texture_state_filter_anisotropic:
				if (sampler_state != D3DSAMP_MAGFILTER)
				{
					value = D3DTEXF_ANISOTROPIC;
				}
				else
				{
					value = D3DTEXF_LINEAR;
				}
				break;
			case _shader_texture_state_filter_quincunx:
			case _shader_texture_state_filter_gaussian_cubic:
				error(_error_silent, "### DX9 tag '%s' using unsupported filter type", m_name);
				value = D3DTEXF_LINEAR;
				break;
			default:
				match_unreachable(THIS_FILE, 4119);
			}

			switch (index)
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

		unsigned long anisotropy = 1;
		if (filter_state && !default_anisotropy)
		{
			switch (filter_state->anisotropy)
			{
			case _shader_texture_state_anisotropy_none: anisotropy = 1; break;
			case _shader_texture_state_anisotropy_2_tap: anisotropy = 2; break;
			case _shader_texture_state_anisotropy_3_tap: anisotropy = 3; break;
			case _shader_texture_state_anisotropy_4_tap: anisotropy = 4; break;
			default:
				match_unreachable(THIS_FILE, 4175);
			}
		}
		new_texture_state->maximum_anisotropy = anisotropy;

		if (texture_state->kill_state.count > 0)
		{
			error(_error_silent, "### DX9 tag '%s' uses alphakill", m_name);
		}

		if (texture_state->misc_state.count > 0)
		{
			s_shader_texture_state_misc_state const *misc_state = TAG_BLOCK_GET_ELEMENT(&texture_state->misc_state, 0, s_shader_texture_state_misc_state);

			unsigned long color_sign = 0;
			new_texture_state->border_color = misc_state->border_color;

			if (TEST_FLAG(misc_state->component_sign_flags, 0) ||
				TEST_FLAG(misc_state->component_sign_flags, 1) ||
				TEST_FLAG(misc_state->component_sign_flags, 2) ||
				TEST_FLAG(misc_state->component_sign_flags, 3))
			{
				error(_error_silent, "### DX9 tag '%s' has one or more colorsign bits set", m_name);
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
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		s_shader_texture_state const *texture_state = &texture->state;

		for (long constant_index = 0; constant_index < texture_state->constants.count; constant_index++)
		{
			s_shader_state_constant const *constant = TAG_BLOCK_GET_ELEMENT(&texture_state->constants, constant_index, s_shader_state_constant);

			add_texture_state_parameter((word)texture_index, constant->constant, constant->source_parameter_name);
		}
	}

	return true;
}

bool c_shader_postprocess_builder_new::bitmap_is_dynamic(long texture_index) const
{
	bool dynamic = false;

	return dynamic;
}

bool c_shader_postprocess_builder_new::build_textures(void)
{
	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);
		long parameter_index = find_bitmap_parameter(texture->source_parameter_name);

		add_texture((word)texture_index, (short)parameter_index, texture->source_extern);
	}

	return true;
}

/* nothing calls these two, their names are guesses */
bool c_shader_postprocess_builder_new::build_vertex_shader(void)
{
	return true;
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
		s_vertex_shader_constant_info vertex_constant;

		vertex_constant.constant_index = source_constant->register_index;
		vertex_constant.register_bank = source_constant->register_bank;
		vertex_constant.transform_index = find_bitmap_parameter(source_constant->parameter_name);
		vertex_constant.component_mask = source_constant->component_mask;
		vertex_constant.texture_stage_index = source_constant->scale_by_texture_stage;

		if (vertex_constant.texture_stage_index != 0)
		{
			word texture_stage_index = vertex_constant.texture_stage_index - 1;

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
							SET_FLAG(texture->flags, _shader_postprocess_texture_scales_vertex_constant_bit, true);
						}
					}
				}
			}
			else
			{
				vertex_constant.texture_stage_index = 0;
			}
		}

		success = add_vertex_constant(source_constant->parameter_name, &vertex_constant);
	}

	return true;
}

bool c_shader_postprocess_builder_new::build_pixel_shader(void)
{
	bool success;

	match_assert(THIS_FILE, 4387, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 4388, m_pass_postprocess_implementation!=NULL);
	success = build_pixel_shader_texture_modes() && build_pixel_shaders() && build_vertex_shader();

	return success;
}

void c_shader_postprocess_builder_new::evaluate_constant(s_shader_pass_postprocess_constant_new const *constant, real_vector4d *result) const
{
	if (constant->component_mask < _shader_component_mask_x_uniform_scale)
	{
		if (constant->component_mask != _shader_component_mask_xyz_rgb_color)
		{
			real value = evaluate_value(constant->parameter_name);

			result->n[constant->component_mask] = value;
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
		s_shader_bitmap_transform bitmap;
		real rotation_sine;
		real rotation_cosine;
		real_matrix4x3 xform;
		real scale_x;
		real scale_y;

		evaluate_bitmap_transform(constant->parameter_name, &bitmap);
		rotation_sine = 0.0f;
		rotation_cosine = 1.0f;
		scale_x = bitmap.scale.i;
		scale_y = bitmap.scale.j;
		csmemset(&xform, 0, sizeof(xform));

		if (!realcmp(bitmap.rotation_angle, 0.0f))
		{
			rotation_sine = sine(bitmap.rotation_angle * k_2pi);
			rotation_cosine = cosine(bitmap.rotation_angle * k_2pi);
		}

		xform.forward.i = scale_x * rotation_cosine;
		xform.left.i = -scale_x * rotation_sine;
		xform.position.x = (1.0f - rotation_cosine + rotation_sine) * scale_x * 0.5f + bitmap.translation.i;
		xform.forward.j = scale_y * rotation_sine;
		xform.left.j = scale_y * rotation_cosine;
		xform.position.y = (1.0f - rotation_cosine - rotation_sine) * scale_y * 0.5f + bitmap.translation.j;
		xform.up.k = bitmap.scale.k;
		xform.position.z = bitmap.translation.k;

		switch (constant->component_mask)
		{
		case _shader_component_mask_x_uniform_scale:
		case _shader_component_mask_y_uniform_scale:
		case _shader_component_mask_z_uniform_scale:
		case _shader_component_mask_w_uniform_scale:
			result->n[constant->component_mask - _shader_component_mask_x_uniform_scale] = xform.forward.i;
			break;
		case _shader_component_mask_xy_2d_scale:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			break;
		case _shader_component_mask_zw_2d_scale:
			result->k = xform.forward.i;
			result->l = xform.left.j;
			break;
		case _shader_component_mask_xy_2d_translation:
			result->i = xform.position.x;
			result->j = xform.position.y;
			break;
		case _shader_component_mask_zw_2d_translation:
			result->k = xform.position.x;
			result->l = xform.position.y;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			result->k = xform.position.x;
			result->l = xform.position.y;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			result->i = xform.forward.i;
			result->j = xform.left.i;
			result->k = 0.0f;
			result->l = xform.position.x;
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			result->i = xform.forward.j;
			result->j = xform.left.j;
			result->k = 0.0f;
			result->l = xform.position.y;
			break;
		case _shader_component_mask_xyz_3d_scale:
			result->i = xform.forward.i;
			result->j = xform.left.j;
			result->k = xform.up.k;
			break;
		case _shader_component_mask_xyz_3d_translation:
			result->i = xform.position.x;
			result->j = xform.position.y;
			result->k = xform.position.z;
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
			result->i = xform.forward.i;
			result->j = xform.left.i;
			result->k = xform.up.i;
			result->l = xform.position.x;
			break;
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
			result->i = xform.forward.j;
			result->j = xform.left.j;
			result->k = xform.up.j;
			result->l = xform.position.y;
			break;
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			result->i = xform.forward.k;
			result->j = xform.left.k;
			result->k = xform.up.k;
			result->l = xform.position.z;
			break;
		default:
			match_unreachable(THIS_FILE, 4528);
		}
	}
}


bool c_shader_postprocess_builder_new::build_pixel_shader_texture_modes(void)
{
	match_assert(THIS_FILE, 4539, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 4540, m_pass_postprocess_implementation!=NULL);

	if (m_source_implementation->pixel_shader_code.size > 1)
	{
		for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
		{
			s_shader_pass_texture *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);

			texture->bitmap_type = (word)shader_bitmap_type_from_texture_mode(texture->mode);
		}
	}

	return true;
}

/* The names of the functions from here to build_pixel_shaders are ours. */
static void get_pixel_shader_file_name(char *file_name, long maximum_length, char const *tag_name, long implementation_index, char const *extension)
{
	long index;

	csnzprintf(file_name, maximum_length, "%s", tag_name);

	for (index = 0; file_name[index]; index++)
	{
		if (file_name[index] == '\\' || file_name[index] == '/')
		{
			file_name[index] = '_';
		}
	}

	csnzprintf(file_name + index, maximum_length - index, "_%ld.%s", implementation_index, extension);
}

/* Reads the rest of a line "#case $extern=value $extern=value ...". */
bool c_shader_postprocess_builder_new::read_pixel_shader_case(char **code, s_pixel_shader_case *pixel_shader_case)
{
	bool success = true;
	char *line = *code;
	bool first_case = m_pixel_shader_case_extern_count == 0;
	char *extern_name;
	long variable_count = 0;

	while (success)
	{
		while (isspace((byte)*line) && *line != '\n')
		{
			line++;
		}

		if (*line == '\0' || *line == '\n')
		{
			break;
		}

		if (*line != '$')
		{
			error(_error_silent, "invalid #case line in tag '%s''s pixel shader - missing '$'", m_name);
			success = false;
		}

		if (success)
		{
			line++;
			extern_name = line;

			while (*line != '\0' && *line != '\n' && *line != '=')
			{
				line++;
			}

			if (*line != '=')
			{
				error(_error_silent, "invalid #case line in tag '%s''s pixel shader - missing '='", m_name);
				success = false;
			}
		}

		if (success)
		{
			bool valid_extern;
			short parameter_index;
			s_shader_pass_parameter *parameter;

			*line = '\0';
			line++;
			valid_extern = true;
			parameter_index = find_pass_parameter(extern_name);
			parameter = NULL;

			if (parameter_index == NONE)
			{
				valid_extern = false;
			}
			else
			{
				parameter = &m_shader_pass_parameters.element(parameter_index);

				if (parameter->source_extern == 0 || parameter->type != _shader_parameter_type_switch)
				{
					valid_extern = false;
				}
			}

			if (!valid_extern)
			{
				error(_error_silent, "#switch variable %s is not a valid extern in tag '%s'", extern_name, m_name);
				success = false;
			}
			else if (first_case)
			{
				m_pixel_shader_case_externs[variable_count++] = get_remapped_extern_index(parameter->source_extern);
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4731, m_pass_postprocess_implementation->required_switch_externs), m_pixel_shader_case_externs[variable_count - 1], true);
			}
			else if (m_pixel_shader_case_externs[variable_count++] != get_remapped_extern_index(parameter->source_extern))
			{
				error(_error_silent, "all #case statements do not use the same variables in the same order in tag '%s'", m_name);
				success = false;
			}
		}

		if (success)
		{
			long value;

			if (!read_integer(&line, &value) || value < 0 || value >= 32)
			{
				error(_error_silent, "#case line missing or invalid integer case enum index in tag '%s'", m_name);
				success = false;
			}
			else
			{
				pixel_shader_case->values[variable_count - 1] = (byte)value;
			}
		}
	}

	if (first_case)
	{
		m_pixel_shader_case_extern_count = variable_count;
	}
	else if (m_pixel_shader_case_extern_count != variable_count)
	{
		error(_error_silent, "all #case statements not the same length in tag '%s'", m_name);
		success = false;
	}

	if (success)
	{
		*code = line;
	}

	return success;
}

static bool read_integer(char **string, long *result)
{
	char *character = *string;
	long value;

	if (!isdigit((byte)*character))
	{
		return false;
	}

	value = 0;

	do
	{
		value = value * 10 + *character - '0';
		character++;
	}
	while (isdigit((byte)*character));

	*string = character;
	*result = value;

	return true;
}

/* Nothing calls it; the components are red, green, blue, alpha. */
void set_color_component(unsigned long *color, long component, byte value)
{
	long shift = 0;
	unsigned long mask;

	switch (component)
	{
	case 0:
		shift = 16;
		break;
	case 1:
		shift = 8;
		break;
	case 2:
		shift = 0;
		break;
	case 3:
		shift = 24;
		break;
	default:
		match_assert(THIS_FILE, 4811, false);
	}

	mask = 0xff << shift;
	*color = (*color & ~mask) | (value << shift);
}

bool c_shader_postprocess_builder_new::compile_pixel_shader(long shader_index, char const *code)
{
	bool success = true;
	s_pixel_shader *pixel_shader = NULL;
	long new_shader_index = tag_block_add_element(&m_pass_postprocess_implementation->pixel_shaders);
	D3DXMACRO regular_pixel_shader_defines[k_maximum_pixel_shader_defines];
	char definestrings[k_maximum_pixel_shader_defines][256];
	long index;

	if (shader_index == NONE)
	{
		error(_error_silent, "out of memory");
		success = false;
	}

	match_assert(THIS_FILE, 4860, shader_index == new_shader_index);
	index = 0;

	for (long texture_index = 0; texture_index < m_source_implementation->textures.count; texture_index++)
	{
		s_shader_pass_texture const *texture = TAG_BLOCK_GET_ELEMENT(&m_source_implementation->textures, texture_index, s_shader_pass_texture);

		if (texture->source_extern == _shader_texture_extern_lightmap)
		{
			csnzprintf(definestrings[index], sizeof(definestrings[index]), NONE, "CENTROID%i", texture_index);
			regular_pixel_shader_defines[index].Name = definestrings[index];
			regular_pixel_shader_defines[index].Definition = "1";
			index++;

			if (index >= k_maximum_pixel_shader_defines)
			{
				success = false;
			}
		}
	}

	regular_pixel_shader_defines[index].Name = NULL;
	regular_pixel_shader_defines[index].Definition = NULL;

	if (success)
	{
		pixel_shader = (s_pixel_shader *)tag_block_get_element(&m_pass_postprocess_implementation->pixel_shaders, shader_index);
		csmemset(pixel_shader, 0, sizeof(pixel_shader->runtime_shaders));
		tag_block_resize(&pixel_shader->constant_defaults, 32);

		for (index = 0; index < 32; index++)
		{
			s_pixel_shader_constant_defaults *constant_defaults = pixel_shader->get_constant_defaults(index);

			constant_defaults->value = 0;
		}
	}

	if (success)
	{
		for (index = 0; index < k_pixel_shader_version_count; index++)
		{
			ID3DXBuffer *shader_code;
			ID3DXBuffer *errors;
			D3DXMACRO const *defines;
			HRESULT result;

			if (index == 0)
			{
				defines = regular_pixel_shader_defines;
			}
			else
			{
				defines = k_pixel_shader_versions[index].defines;
			}

			result = D3DXCompileShader(code, strlen(code), defines, NULL, "main", k_pixel_shader_versions[index].profile, k_pixel_shader_versions[index].flags, &shader_code, &errors, NULL);

			if (FAILED(result))
			{
				result = D3DXCompileShader(code, strlen(code), defines, NULL, "main", k_pixel_shader_fallback_versions[index].profile, k_pixel_shader_fallback_versions[index].flags, &shader_code, &errors, NULL);
			}

			if (SUCCEEDED(result))
			{
				void const *data;
				long size;

				match_assert(THIS_FILE, 4928, shader_code);
				data = shader_code->GetBufferPointer();
				size = shader_code->GetBufferSize();
				pixel_shader->set_code(index, data, size);
			}
			else
			{
				success = false;
				error(_error_silent, "error compiling shader for tag '%s' index %d", m_name, m_implementation_index);

				if (errors)
				{
					void const *data = errors->GetBufferPointer();
					long size = errors->GetBufferSize();

					error(_error_silent, "%-*.*s", size, size, data);
				}
			}

			if (shader_code)
			{
				shader_code->Release();
			}

			if (errors)
			{
				errors->Release();
			}
		}
	}

	return success;
}

/* Reads the lines "#const C<register>.<component> = $<extern>" or "= <function>:$<extern>" in front of the code. */
bool c_shader_postprocess_builder_new::read_pixel_shader_constants(char **code)
{
	bool success = true;
	char *shader = *code;
	long const_register_index = 0;
	long component_mask = _shader_component_mask_x_value;
	char *line_end = NULL;

	while (string_begins_with(shader, "#const") && success)
	{
		if (success)
		{
			line_end = strchr(shader, '\n');

			if (line_end)
			{
				*line_end = '\0';
			}

			trim_trailing_white_space(shader);
			shader += strlen("#const");

			while (isspace((byte)*shader))
			{
				shader++;
			}

			if (*shader++ != 'C')
			{
				error(_error_silent, "expected const register in tag '%s'", m_name);
				success = false;
			}
			else if (!read_integer(&shader, &const_register_index))
			{
				error(_error_silent, "expected const register index in tag '%s'", m_name);
				success = false;
			}
		}

		if (success)
		{
			if (*shader++ != '.')
			{
				error(_error_silent, "expected '.mask' after C# register in tag '%s'.", m_name);
			}
			else
			{
				switch (*shader)
				{
				case 'r':
					if (string_begins_with(shader, "rgb"))
					{
						component_mask = _shader_component_mask_xyz_rgb_color;
						shader += strlen("rgb");
					}
					else
					{
						component_mask = _shader_component_mask_x_value;
						shader++;
					}
					break;
				case 'g':
					component_mask = _shader_component_mask_y_value;
					shader++;
					break;
				case 'b':
					component_mask = _shader_component_mask_z_value;
					shader++;
					break;
				case 'a':
					component_mask = _shader_component_mask_w_value;
					shader++;
					break;
				default:
					error(_error_silent, "invalid component mask on C# register in tag '%s'.", m_name);
					success = false;
				}
			}
		}

		if (success)
		{
			while (isspace((byte)*shader))
			{
				shader++;
			}

			if (*shader++ != '=')
			{
				error(_error_silent, "expected '=' in tag '%s'", m_name);
				success = false;
			}
			else
			{
				while (isspace((byte)*shader))
				{
					shader++;
				}
			}
		}

		if (success)
		{
			if (*shader == '$')
			{
				s_pixel_shader_constant_info pixel_constant;
				char *function_end;
				long function_index;
				string_id parameter_name;
				long parameter_index;

				csmemset(&pixel_constant, 0, sizeof(pixel_constant));
				pixel_constant.constant_index = const_register_index;
				pixel_constant.scale_bias = false;
				pixel_constant.component_mask = component_mask;
				pixel_constant.value_function = 0;
				shader++;
				function_end = strchr(shader, ':');

				if (function_end)
				{
					if (component_mask == _shader_component_mask_xyz_rgb_color)
					{
						error(_error_silent, "constant functions not supported on vector parms in tag '%s'.", m_name);
						success = false;
					}
					else
					{
						for (function_index = 0; k_pixel_shader_constant_functions[function_index].name; function_index++)
						{
							if (string_begins_with(shader, k_pixel_shader_constant_functions[function_index].name))
							{
								break;
							}
						}

						if (!k_pixel_shader_constant_functions[function_index].name)
						{
							error(_error_silent, "invalid constant function in tag '%s'.", m_name);
							success = false;
						}
						else
						{
							pixel_constant.value_function = k_pixel_shader_constant_functions[function_index].value_function;
						}
					}

					shader = function_end + 1;
				}

				parameter_name = string_id_new(shader);
				parameter_index = find_pass_parameter(parameter_name);

				if (parameter_index != NONE)
				{
					if (component_mask == _shader_component_mask_xyz_rgb_color)
					{
						s_shader_pass_parameter const *parameter = &m_shader_pass_parameters.element(parameter_index);

						if (parameter->type == _shader_parameter_type_color)
						{
							long extern_index = parameter->source_extern;

							if (extern_index != 0)
							{
								pixel_constant.scale_bias = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 5136, k_vector_colors), get_remapped_extern_index(extern_index));
							}

							success = add_pixel_constant(parameter_name, &pixel_constant);
						}
						else
						{
							error(_error_silent, "tag '%s' uses extern '%s' with mismatched type", m_name, shader);
							success = false;
						}
					}
					else if (m_shader_pass_parameters.element(parameter_index).type == _shader_parameter_type_value)
					{
						success = add_pixel_constant(parameter_name, &pixel_constant);
					}
					else
					{
						error(_error_silent, "tag '%s' uses extern '%s' with mismatched type", m_name, shader);
						success = false;
					}
				}
				else
				{
					error(_error_silent, "tag '%s' references undefined extern '%s'.", m_name, shader);
					success = false;
				}
			}
			else
			{
				error(_error_silent, "$ or integer expected in tag '%s'", m_name);
			}
		}

		if (!line_end)
		{
			break;
		}
		else
		{
			shader = line_end + 1;
		}
	}

	*code = shader;

	return success;
}

static bool string_begins_with(char const *string, char const *prefix)
{
	return strncmp(string, prefix, strlen(prefix)) == 0;
}

static void trim_trailing_white_space(char *string)
{
	char *character = string + strlen(string) - 1;

	while (character >= string && isspace((byte)*character))
	{
		character--;
	}

	*++character = '\0';
}

/* Compiles the file that a tool wrote for this implementation: a header of #const lines and one shader, or one shader after each #case line. */
bool c_shader_postprocess_builder_new::build_pixel_shaders(void)
{
	bool success = true;
	char psh_file[256];
	s_file_reference shader_source;
	unsigned long size;
	char *source;

	match_assert(THIS_FILE, 5193, m_source_implementation!=NULL);
	match_assert(THIS_FILE, 5194, m_pass_postprocess_implementation!=NULL);
	get_pixel_shader_file_name(psh_file, sizeof(psh_file), m_name, m_implementation_index, "psh");
	file_reference_create_from_path(&shader_source, "tags\\rasterizer\\pixel_shaders_dx9", true);
	file_reference_set_name(&shader_source, psh_file);
	source = (char *)file_read_into_memory_with_null_padding(&shader_source, &size, 1);

	if (!source)
	{
		success = false;
	}

	if (success)
	{
		char *line = source;
		long shader_count;
		s_pixel_shader_case shader_cases[k_maximum_pixel_shaders_per_implementation];

		for (;;)
		{
			if (*line != ';')
			{
				break;
			}

			line = strchr(line, '\n');

			while (line && isspace((byte)*line))
			{
				line++;
			}

			if (!line || *line == '\0')
			{
				break;
			}
		}

		success = read_pixel_shader_constants(&line);
		shader_count = 0;
		m_pixel_shader_case_extern_count = 0;

		if (!string_begins_with(line, "#case"))
		{
			success = compile_pixel_shader(0, line);
			shader_count = 1;
		}
		else
		{
			while (success)
			{
				line += strlen("#case");

				while (isspace((byte)*line) && *line != '\n')
				{
					line++;
				}

				shader_cases[shader_count].shader_index = (byte)shader_count;
				success = read_pixel_shader_case(&line, &shader_cases[shader_count]);

				if (success)
				{
					char *next_case;

					while (isspace((byte)*line))
					{
						line++;
					}

					next_case = strstr(line, "#case");

					if (next_case)
					{
						*next_case = '\0';
					}

					success = compile_pixel_shader(shader_count++, line);

					if (!next_case)
					{
						break;
					}

					*next_case = '#';
					line = next_case;
				}
			}
		}

		tag_block_resize(&m_pass_postprocess_implementation->pixel_shader_extern_map, m_pixel_shader_case_extern_count);

		if (m_pixel_shader_case_extern_count)
		{
			long index;
			long extern_index;

			for (index = 0; index < m_pixel_shader_case_extern_count; index++)
			{
				s_pixel_shader_extern_map *extern_map = m_pass_postprocess_implementation->get_pixel_shader_extern_map(index);

				extern_map->switch_parameter_index = (char)m_pixel_shader_case_externs[index];
				extern_map->case_scale = 0;
			}

			long max_case[k_maximum_pixel_shader_case_externs];

			csmemset(max_case, 0, sizeof(max_case));

			for (index = 0; index < shader_count; index++)
			{
				for (extern_index = 0; extern_index < m_pixel_shader_case_extern_count; extern_index++)
				{
					max_case[extern_index] = MAX(max_case[extern_index], shader_cases[index].values[extern_index]);
				}
			}

			m_pass_postprocess_implementation->get_pixel_shader_extern_map(0)->case_scale = 1;

			for (index = 1; index < m_pixel_shader_case_extern_count; index++)
			{
				m_pass_postprocess_implementation->get_pixel_shader_extern_map(index)->case_scale = m_pass_postprocess_implementation->get_pixel_shader_extern_map(index - 1)->case_scale * (max_case[index - 1] + 1);
			}

			long index_count = (max_case[m_pixel_shader_case_extern_count - 1] + 1) * m_pass_postprocess_implementation->get_pixel_shader_extern_map(m_pixel_shader_case_extern_count - 1)->case_scale;

			if (!index_count)
			{
				index_count = 1;
			}

			tag_block_resize(&m_pass_postprocess_implementation->pixel_shader_indices, index_count);

			for (index = 0; index < index_count; index++)
			{
				m_pass_postprocess_implementation->get_pixel_shader_index(index)->shader_index = (byte)NONE;
			}

			for (index = 0; index < shader_count; index++)
			{
				long pixel_shader_index = 0;

				for (extern_index = 0; extern_index < m_pixel_shader_case_extern_count; extern_index++)
				{
					pixel_shader_index += shader_cases[index].values[extern_index] * m_pass_postprocess_implementation->get_pixel_shader_extern_map(extern_index)->case_scale;
				}

				m_pass_postprocess_implementation->get_pixel_shader_index(pixel_shader_index)->shader_index = (byte)index;
			}
		}
	}

	return success;
}

bool c_shader_postprocess_builder_new::build_default_render_states(void)
{
	match_assert(THIS_FILE, 5357, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 5358, m_pass_postprocess_implementation!=NULL);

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
				s_render_state *new_render_state = tag_block_index_add_element<s_render_state>(&m_pass_postprocess_definition->render_states, m_pass_postprocess_implementation->default_render_states);

				*new_render_state = *default_render_state;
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


void c_shader_postprocess_builder_new::evaluate_bitmap(s_shader_postprocess_bitmap_parameter const &parameter, s_shader_postprocess_bitmap_new *bitmap) const
{
	s_shader_parameter const *shader_parameter = get_shader_parameter(parameter.parameter_name, _shader_parameter_type_bitmap);
	s_shader_template_parameter const *template_parameter = get_template_parameter(parameter.parameter_name, _shader_parameter_type_bitmap);

	bitmap->bitmap_group_index = parameter.bitmap_group_index;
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
	else if (template_parameter)
	{
		bitmap->bitmap_group_index = template_parameter->default_bitmap.index;
	}

	if (bitmap->bitmap_group_index != NONE)
	{
		bitmap_group const *group = (bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap->bitmap_group_index);
		bitmap_data const *data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 5429, group)->bitmaps, bitmap->bitmap_index, bitmap_data);

		bitmap->log_bitmap_dimension = log((real)MAX(data->width, data->height)) * k_natural_log_2;
	}
	else
	{
		bitmap->log_bitmap_dimension = 0.0f;

		if (global_rasterizer_data)
		{
			bitmap->bitmap_group_index = global_rasterizer_data->default_textures[0].index;
		}
		else if (!strstr(match_assert_return(THIS_FILE, 5444, string_id_get_string_const(parameter.parameter_name)), "lightmap"))
		{
			error(_error_category_shaders, _error_silent, "WARNING: shader '%s' could not resolve bitmap '%s'", m_name, string_id_get_string_const(parameter.parameter_name));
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
	else if (template_parameter)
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
	else if (template_parameter)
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

		if (realcmp(scale, 0.0f))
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
	else if (template_parameter)
	{
		real scale = template_parameter->bitmap_scale;

		if (realcmp(scale, 0.0f))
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

	match_assert(THIS_FILE, 5630, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);
	match_assert(THIS_FILE, 5631, shader_template_parameter!=NULL);

	switch (shader_template_parameter->type)
	{
	case _shader_parameter_type_value:
	case _shader_parameter_type_color:
		allowed = true;
		break;
	case _shader_parameter_type_bitmap:
		allowed = TEST_MASK(animation_property_flags[animation_property_type] & shader_template_parameter->bitmap_animation_flags, shader_template_parameter->bitmap_animation_flags);
		break;
	default:
		match_unreachable(THIS_FILE, 5645);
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

	match_assert(THIS_FILE, 5672, animation_property_type>=0 && animation_property_type<k_number_of_shader_animation_property_types);

	return bitmap_transform_types[animation_property_type];
}

real c_shader_postprocess_builder_new::get_default_bitmap_transform(s_shader_template_parameter const *template_parameter, long bitmap_transform_type) const
{
	unsigned long scale_flags = FLAG_RANGE(_shader_bitmap_transform_type_bitmap_index, _shader_bitmap_transform_type_scale_z);
	real value = 0.0f;

	if (TEST_BIT(scale_flags, bitmap_transform_type))
	{
		if (template_parameter)
		{
			value = template_parameter->bitmap_scale;

			if (realcmp(value, 0.0f))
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

	if (overlay_index == NONE)
	{
		s_shader_postprocess_overlay_new *overlay;

		overlay_index = tag_block_add_element(&shader->overlays);
		overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.duplicate(&animation_property->function);
		overlay->input_name = animation_property->input_name;
		overlay->range_name = animation_property->range_name;
		overlay->time_period = realcmp(animation_property->time_period, 0.0f) ? 1.0f : animation_property->time_period;
	}

	s_shader_postprocess_overlay_reference *reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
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

void c_shader_postprocess_builder_new::add_constant_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, long type, real value) const
{
	long overlay_index = find_constant_overlay(shader, value);

	if (overlay_index == NONE)
	{
		s_shader_postprocess_overlay_new *overlay;

		overlay_index = tag_block_add_element(&shader->overlays);
		overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.set_function_type(c_function_definition::_function_type_constant);
		overlay->function.set_ranged(false);
		overlay->function.set_clamp_range_min(value);
		overlay->function.set_clamp_range_max(value);
		overlay->input_name = (string_id)0;
		overlay->range_name = (string_id)0;
		overlay->time_period = 1.0f;
	}

	s_shader_postprocess_overlay_reference *reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = (short)type;
}

void c_shader_postprocess_builder_new::add_constant_value_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, real value) const
{
	long overlay_index = find_constant_overlay(shader, value);

	if (overlay_index == NONE)
	{
		s_shader_postprocess_overlay_new *overlay;

		overlay_index = tag_block_add_element(&shader->overlays);
		overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);

		overlay->function.set_function_type(c_function_definition::_function_type_constant);
		overlay->function.set_ranged(false);
		overlay->function.set_clamp_range_min(value);
		overlay->function.set_clamp_range_max(value);
		overlay->input_name = (string_id)0;
		overlay->range_name = (string_id)0;
		overlay->time_period = 1.0f;
	}

	s_shader_postprocess_overlay_reference *reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = 0;
}

void c_shader_postprocess_builder_new::add_constant_color_overlay(s_shader_postprocess_definition_new *shader, s_tag_block_index *overlay_references, unsigned long color) const
{
	long overlay_index = NONE;

	if (overlay_index == NONE)
	{
		s_shader_postprocess_overlay_new *overlay;

		overlay_index = tag_block_add_element(&shader->overlays);
		overlay = TAG_BLOCK_GET_ELEMENT(&shader->overlays, overlay_index, s_shader_postprocess_overlay_new);
		overlay->function.set_function_type(c_function_definition::_function_type_constant);
		overlay->function.set_ranged(false);
		overlay->function.set_color_graph_type(c_function_definition::_function_color_graph_type_one_color);
		overlay->function.set_color(0, color);
		overlay->input_name = (string_id)0;
		overlay->range_name = (string_id)0;
		overlay->time_period = 1.0f;
	}

	s_shader_postprocess_overlay_reference *reference = tag_block_index_add_element<s_shader_postprocess_overlay_reference>(&shader->overlay_references, *overlay_references);
	reference->overlay_index = (short)overlay_index;
	reference->type = 0;
}

void c_shader_postprocess_builder_new::add_render_state(byte state_index, unsigned long value)
{
	s_render_state *render_state;

	match_assert(THIS_FILE, 5711, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 5712, m_pass_postprocess_implementation!=NULL);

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
	match_vassert(THIS_FILE, 5770, FALSE, "0");
	match_assert(THIS_FILE, 5771, stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 5772, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 5773, m_pass_postprocess_implementation!=NULL);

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

			extern_reference->extern_index = (byte)extern_index;
			extern_reference->info.render_state.render_state = constant;
			extern_reference->info.render_state.parameter_type = (byte)parameter->type;

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5741, m_pass_postprocess_implementation->required_value_externs), extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5745, m_pass_postprocess_implementation->required_color_externs), extern_index, true);
			}
		}
		else
		{
			s_shader_pass_postprocess_constant_info_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->render_state_info);

			match_assert(THIS_FILE, 5752, new_constant);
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

void c_shader_postprocess_builder_new::add_texture_state_parameter(word stage_index, word constant, string_id parameter_name)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);

	if (parameter)
	{
		if (parameter->source_extern != 0)
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->texture_state_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			extern_reference->extern_index = (byte)extern_index;
			extern_reference->info.texture_state.texture_state = constant;
			extern_reference->info.texture_state.texture_stage_index = stage_index;
			extern_reference->info.texture_state.parameter_type = (byte)parameter->type;

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5805, m_pass_postprocess_implementation->required_value_externs), extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5809, m_pass_postprocess_implementation->required_color_externs), extern_index, true);
			}
		}
		else
		{
			s_shader_pass_postprocess_constant_info_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->texture_state_info);

			match_assert(THIS_FILE, 5816, new_constant);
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

void c_shader_postprocess_builder_new::add_texture(word stage_index, short parameter_index, short extern_index)
{
	s_shader_pass_postprocess_texture_new *texture;

	match_assert(THIS_FILE, 5835, stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 5836, m_pass_postprocess_definition!=NULL);
	match_assert(THIS_FILE, 5837, m_pass_postprocess_implementation!=NULL);

	texture = tag_block_index_add_element<s_shader_pass_postprocess_texture_new>(&m_pass_postprocess_definition->textures, m_pass_postprocess_implementation->textures);

	if (texture)
	{
		texture->texture_stage_index = (byte)stage_index;
		texture->bitmap_parameter_index = parameter_index;
		texture->texture_extern_index = (char)extern_index;
		texture->flags = 0;

		if (extern_index != _shader_texture_extern_none && m_pass_postprocess_implementation)
		{
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5849, m_pass_postprocess_implementation->required_texture_externs), extern_index, true);
		}
	}
}

bool c_shader_postprocess_builder_new::add_pixel_constant(string_id parameter_name, s_pixel_shader_constant_info const *constant)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);
	bool success = parameter != NULL;

	if (success)
	{
		if (parameter->source_extern == 0)
		{
			s_shader_pass_postprocess_constant_info_new *new_ps_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->ps_constant_info);
			bool found;

			match_assert(THIS_FILE, 5866, new_ps_constant);
			found = false;
			new_ps_constant->parameter_name = parameter_name;
			new_ps_constant->info.pixel_constant = *constant;

			for (long constant_index = 0; constant_index < m_pass_postprocess_implementation->ps_constants.count && !found; constant_index++)
			{
				s_shader_pass_postprocess_constant_new const *old_constant = m_pass_postprocess_definition->get_constant(m_pass_postprocess_implementation->ps_constants.start_index + constant_index);

				found = old_constant->parameter_name == parameter_name &&
					old_constant->component_mask == constant->component_mask &&
					old_constant->function_index == constant->value_function;
			}

			if (!found)
			{
				s_shader_pass_postprocess_constant_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_new>(&m_pass_postprocess_definition->constants, m_pass_postprocess_implementation->ps_constants);

				new_constant->parameter_name = parameter_name;
				new_constant->component_mask = constant->component_mask;
				new_constant->function_index = constant->value_function;
				new_constant->scale_by_texture_stage = 0;
			}
		}
		else
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->pixel_constant_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5898, m_pass_postprocess_implementation->required_value_externs), extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5902, m_pass_postprocess_implementation->required_color_externs), extern_index, true);
			}

			extern_reference->extern_index = (byte)extern_index;
			extern_reference->info.pixel_constant = *constant;
		}
	}

	return success;
}

bool c_shader_postprocess_builder_new::add_vertex_constant(string_id parameter_name, s_vertex_shader_constant_info const *constant)
{
	s_shader_pass_parameter const *parameter = get_pass_parameter(parameter_name);
	bool success = parameter != NULL;

	if (success)
	{
		if (parameter->source_extern == 0 && constant->texture_stage_index == 0)
		{
			bool found = false;
			s_shader_pass_postprocess_constant_info_new *new_vs_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_info_new>(&m_pass_postprocess_definition->constant_info, m_pass_postprocess_implementation->vs_constant_info);

			match_assert(THIS_FILE, 5927, new_vs_constant);
			new_vs_constant->parameter_name = parameter_name;
			new_vs_constant->info.vertex_constant = *constant;

			for (long constant_index = 0; constant_index < m_pass_postprocess_implementation->vs_constants.count && !found; constant_index++)
			{
				s_shader_pass_postprocess_constant_new const *old_constant = m_pass_postprocess_definition->get_constant(m_pass_postprocess_implementation->vs_constants.start_index + constant_index);

				found = old_constant->parameter_name == parameter_name &&
					old_constant->component_mask == constant->component_mask &&
					old_constant->scale_by_texture_stage == constant->texture_stage_index;
			}

			if (!found)
			{
				s_shader_pass_postprocess_constant_new *new_constant = tag_block_index_add_element<s_shader_pass_postprocess_constant_new>(&m_pass_postprocess_definition->constants, m_pass_postprocess_implementation->vs_constants);

				new_constant->parameter_name = parameter_name;
				new_constant->component_mask = constant->component_mask;
				new_constant->function_index = 0;
				new_constant->scale_by_texture_stage = constant->texture_stage_index;
			}
		}
		else
		{
			s_shader_pass_postprocess_extern_new *extern_reference = tag_block_index_add_element<s_shader_pass_postprocess_extern_new>(&m_pass_postprocess_definition->externs, m_pass_postprocess_implementation->vertex_constant_externs);
			long extern_index = get_remapped_extern_index(parameter->source_extern);

			if (parameter->type == _shader_parameter_type_value)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5957, m_pass_postprocess_implementation->required_value_externs), extern_index, true);
			}
			else if (parameter->type == _shader_parameter_type_color)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 5961, m_pass_postprocess_implementation->required_color_externs), extern_index, true);
			}

			extern_reference->extern_index = (byte)extern_index;
			extern_reference->info.vertex_constant = *constant;
		}
	}

	return success;
}

void c_shader_postprocess_builder_new::build_extern_list(array_template<s_shader_pass_parameter> *parameters, tag_block *output_list, unsigned long *required_externs, long extern_type) const
{
	match_assert(THIS_FILE, 5994, output_list!=NULL);
	match_assert(THIS_FILE, 5995, required_externs!=NULL);

	tag_block_resize(output_list, 0);
	*required_externs = 0;

	for (long parameter_index = 0; parameter_index < parameters->size(); parameter_index++)
	{
		s_shader_pass_parameter const *parameter = parameters->get_element(parameter_index);

		if (parameter->source_extern != 0 && get_extern_type(parameter->source_extern) == extern_type)
		{
			word extern_index = get_remapped_extern_index(parameter->source_extern);
			long element_index = tag_block_add_element(output_list);

			if (element_index != NONE)
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 6016, required_externs), extern_index, true);
			}
		}
	}
}

s_shader_postprocess_implementation_new *c_shader_postprocess_builder_new::get_implementation(s_shader_postprocess_definition_new *shader, long level_of_detail, long layer, long pass, long implementation) const
{
	s_shader_postprocess_level_of_detail_new *lod_ptr = NULL;
	s_tag_block_index *layer_ptr = NULL;
	s_tag_block_index *pass_ptr = NULL;
	s_shader_postprocess_implementation_new *implementation_ptr = NULL;

	if (level_of_detail >= shader->levels_of_detail.count)
	{
		long old_count = shader->levels_of_detail.count;

		tag_block_resize(&shader->levels_of_detail, level_of_detail + 1);
		lod_ptr = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, old_count, s_shader_postprocess_level_of_detail_new);
		csmemset(lod_ptr, 0, (level_of_detail - old_count + 1) * sizeof(s_shader_postprocess_level_of_detail_new));
		lod_ptr = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, level_of_detail, s_shader_postprocess_level_of_detail_new);
		tag_block_index_new(lod_ptr->layers, shader->layers);
	}
	else
	{
		match_assert(THIS_FILE, 6287, level_of_detail==shader->levels_of_detail.count-1);

		lod_ptr = TAG_BLOCK_GET_ELEMENT(&shader->levels_of_detail, level_of_detail, s_shader_postprocess_level_of_detail_new);
	}

	if (layer >= lod_ptr->layers.count)
	{
		long old_count = shader->layers.count;
		long add_count = layer - lod_ptr->layers.count + 1;

		lod_ptr->layers.count += add_count;
		tag_block_resize(&shader->layers, shader->layers.count + add_count);
		layer_ptr = TAG_BLOCK_GET_ELEMENT(&shader->layers, old_count, s_tag_block_index);
		csmemset(layer_ptr, 0, add_count * sizeof(s_tag_block_index));
		layer_ptr = TAG_BLOCK_GET_ELEMENT(&shader->layers, layer + lod_ptr->layers.start_index, s_tag_block_index);
		tag_block_index_new(*layer_ptr, shader->passes);
	}
	else
	{
		match_assert(THIS_FILE, 6307, layer==lod_ptr->layers.count-1);

		layer_ptr = TAG_BLOCK_GET_ELEMENT(&shader->layers, layer + lod_ptr->layers.start_index, s_tag_block_index);
	}

	if (pass >= layer_ptr->count)
	{
		long old_count = shader->passes.count;
		long add_count = pass - layer_ptr->count + 1;

		layer_ptr->count += add_count;
		tag_block_resize(&shader->passes, shader->passes.count + add_count);
		pass_ptr = TAG_BLOCK_GET_ELEMENT(&shader->passes, old_count, s_tag_block_index);
		csmemset(pass_ptr, 0, add_count * sizeof(s_tag_block_index));
		pass_ptr = TAG_BLOCK_GET_ELEMENT(&shader->passes, pass + layer_ptr->start_index, s_tag_block_index);
		tag_block_index_new(*pass_ptr, shader->implementations);
	}
	else
	{
		match_assert(THIS_FILE, 6327, pass==layer_ptr->count-1);

		pass_ptr = TAG_BLOCK_GET_ELEMENT(&shader->passes, pass + layer_ptr->start_index, s_tag_block_index);
	}

	if (implementation >= pass_ptr->count)
	{
		long old_count = shader->implementations.count;
		long add_count = implementation - pass_ptr->count + 1;

		pass_ptr->count += add_count;
		tag_block_resize(&shader->implementations, shader->implementations.count + add_count);
		implementation_ptr = TAG_BLOCK_GET_ELEMENT(&shader->implementations, old_count, s_shader_postprocess_implementation_new);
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
		match_assert(THIS_FILE, 6351, implementation==pass_ptr->count-1);

		implementation_ptr = TAG_BLOCK_GET_ELEMENT(&shader->implementations, implementation + pass_ptr->start_index, s_shader_postprocess_implementation_new);
	}

	SET_FLAG(lod_ptr->available_layer_flags, layer, true);

	return implementation_ptr;
}

s_shader_pass_parameter const *c_shader_postprocess_builder_new::get_pass_parameter(string_id name) const
{
	short parameter_index = find_pass_parameter(name);

	if (parameter_index != NONE)
	{
		return m_shader_pass_parameters.get_element(parameter_index);
	}

	return NULL;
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

long c_shader_postprocess_builder_new::find_constant(array_template<s_shader_pass_postprocess_constant_new> *constants, string_id parameter_name, long component_mask, long function_index, long scale_by_texture_stage)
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

long c_shader_postprocess_builder_new::find_pixel_constant(string_id parameter_name, long component_mask, long function_index)
{
	return find_constant(&m_pixel_constants, parameter_name, component_mask, function_index, 0);
}

long c_shader_postprocess_builder_new::find_vertex_constant(string_id parameter_name, long component_mask, long scale_by_texture_stage)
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
	match_assert(THIS_FILE, 6407, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 6408, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 6409, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].dynamic == true;
}

bool c_shader_postprocess_builder_new::extern_depends_on_shader(word extern_index) const
{
	match_assert(THIS_FILE, 6417, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 6418, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 6419, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return TEST_FLAG(g_extern_remapping[extern_index].dependency_flags, _shader_extern_dependency_shader);
}

word c_shader_postprocess_builder_new::get_extern_type(word extern_index) const
{
	match_assert(THIS_FILE, 6427, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 6428, g_extern_remapping[extern_index].global_extern_index==extern_index);
	match_assert(THIS_FILE, 6429, g_extern_remapping[extern_index].remapped_extern_index!=NONE);

	return g_extern_remapping[extern_index].parameter_type;
}

word c_shader_postprocess_builder_new::get_remapped_extern_index(word extern_index) const
{
	match_assert(THIS_FILE, 6437, extern_index<NUMBEROF(g_extern_remapping));
	match_assert(THIS_FILE, 6438, g_extern_remapping[extern_index].global_extern_index==extern_index);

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

		success = true;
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

		success = true;
		compiler.initialize(NULL, NULL, NULL, shader_template);
		success = compiler.build_template(shader_template, tag_get_name(shader_template_index));

		if (!success)
		{
			match_assert(THIS_FILE, 6504, shader_template);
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
