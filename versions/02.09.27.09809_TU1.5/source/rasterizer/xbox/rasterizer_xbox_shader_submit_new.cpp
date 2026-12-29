/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: check the selected pixel shader tables in the loaded tag data. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "interface/new_hud.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_texture_camera.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"

#include <stddef.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_shader_submit_new.cpp"

enum e_state_constant_parameter_type
{
	_state_constant_parameter_type_color = 0,
	_state_constant_parameter_type_real,
	_state_constant_parameter_type_long,
	k_state_constant_parameter_type_count
};

enum
{
	k_state_constant_render_state_count = 7,
	k_state_constant_texture_state_count = 10
};

/* What happens to a value on its way into a constant. */
enum e_shader_value_function
{
	_shader_value_function_identity = 0,
	_shader_value_function_one_minus,
	_shader_value_function_cosine,
	_shader_value_function_one_minus_cosine,
	_shader_value_function_sine,
	_shader_value_function_one_minus_sine,
	k_shader_value_function_count
};

enum e_shader_pixel_constant_flags
{
	/* The constant is a vector, which has to be moved from -1..1 to 0..1. */
	_shader_pixel_constant_bias_bit = 0
};

enum
{
	/* The combiner index of constants that belong to the final combiner. */
	k_final_combiner_index = 8
};

enum
{
	_pixel_shader_permutation_has_final_combiner_bit = 0
};

enum
{
	/* The components of a color, and all three of them. */
	k_number_of_shader_pass_pixel_shader_constant_component_masks = _shader_component_mask_xyz_rgb_color + 1
};

enum
{
	/* Where m_cn_constants begins in the constants of the vertex shader, which count from -96. */
	k_first_cn_constant = 18 - 96
};

enum
{
	/* textures with this flag are always set with the most detailed mipmap level */
	_shader_bitmap_state_highest_detail_bit = 0
};

/* Textures are set again when they need a more detailed level than the one they have, which lies between these. */
static real const k_minimum_mipmap_lod = 0.0f;
static real const k_maximum_mipmap_lod = 2.0f;
static real const k_maximum_desired_mipmap_lod = 4.0f;
static real const k_mipmap_lod_bias = 0.5f;
/* an original bug: natural logarithms are multiplied by this to get base 2, they should be divided;
   the levels of detail come out at half their value and more detailed mipmaps than needed are loaded */
static real const k_natural_log_2 = 0.6931472f;

enum
{
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES = 10000,
	MAXIMUM_SHADER_SUBMITS_PER_FRAME = 14336,
	k_shader_submit_record_level_of_detail_count = 4
};

/* s_shader_pass_postprocess_texture_new.flags */
enum
{
	_shader_pass_texture_linear_dimensions_bit = 1
};

/* ---------- macros */

#define SET_MASKED_BITS(value, mask, bits) ((value) = ((value) & ~(mask)) | ((bits) & (mask)))

/* The alpha of one pixel32 and the color of another. */
#define PIXEL32_FROM_ALPHA_AND_COLOR(a, c) ((((a) >> 24) << 24) | ((((c) >> 16) & 0xff) << 16) | ((((c) >> 8) & 0xff) << 8) | ((c) & 0xff))

/* ---------- types */

/* A render state or texture stage state that shaders can change. */
struct s_state_constant
{
	word state;
	byte state_index;
	byte parameter_type;
};

/* A bitmap of a shader or of a texture stage, and how it is transformed. */
struct s_shader_bitmap_state
{
	long bitmap_group_index;
	unsigned long flags;
	long width;
	long height;
	real mipmap_lod;
	real log_bitmap_dimension;
	union
	{
		real transform[10];
		struct
		{
			real bitmap_index;
			real_vector3d scale;
			real_vector3d translation;
			real rotation;
		};
	};
};

#pragma pack(push, 1)

/* The tags of the old interface, which c_shader_submission_interface_new has replaced. */
struct s_shader_gpu_texture_stage_state
{
	byte state;
	byte texture_stage_index;
	unsigned long value;
};

struct s_shader_gpu_render_state_parameter
{
	byte parameter_index;
	byte parameter_type;
	byte state_index;
};

struct s_shader_gpu_texture_stage_state_parameter
{
	byte parameter_index;
	byte parameter_type;
	byte state_index;
	byte texture_stage_index;
};

struct s_shader_gpu_texture
{
	byte texture_stage_index;
	char bitmap_parameter_index;
	char texture_extern_index;
	byte flags;
};

struct s_shader_gpu_vertex_constant
{
	char constant_index;
	byte parameter_index;
	byte component_mask;
	char texture_stage_index;
};

struct s_shader_gpu_state
{
	tag_block render_states;
	tag_block texture_stage_states;
	tag_block render_state_parameters;
	tag_block texture_stage_state_parameters;
	tag_block textures;
	tag_block vn_constants;
	tag_block cn_constants;
};

struct s_shader_gpu_state_reference
{
	s_tag_block_index render_states;
	s_tag_block_index texture_stage_states;
	s_tag_block_index render_state_parameters;
	s_tag_block_index texture_stage_state_parameters;
	s_tag_block_index textures;
	s_tag_block_index vn_constants;
	s_tag_block_index cn_constants;
};

struct s_shader_postprocess_bitmap
{
	byte parameter_index;
	byte flags;
	long bitmap_group_index;
	real log_bitmap_dimension;
};

struct s_shader_postprocess_bitmap_transform
{
	byte parameter_index;
	byte transform_index;
	real value;
};

struct s_shader_postprocess_value
{
	byte parameter_index;
	real value;
};

struct s_shader_postprocess_color
{
	byte parameter_index;
	real_rgb_color color;
};

struct s_shader_postprocess_bitmap_transform_overlay
{
	byte parameter_index;
	byte transform_index;
	byte animation_property_type;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_postprocess_value_overlay
{
	byte parameter_index;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

struct s_shader_postprocess_color_overlay
{
	byte parameter_index;
	string_id input_name;
	string_id range_name;
	real time_period;
	c_function_definition function;
};

/* Constants of the shader itself: of the vn registers, which are vertex data, or of the cn ones. */
struct s_shader_postprocess_vertex_shader_constant
{
	byte constant_index;
	byte constant_bank;
	real_vector4d value;
};

struct s_shader_postprocess_pass
{
	tag_reference pass;
	s_tag_block_index implementations;
};

struct s_shader_postprocess_implementation
{
	s_shader_gpu_state_reference gpu_constant_state;
	s_shader_gpu_state_reference gpu_volatile_state;
	s_tag_block_index bitmaps;
	s_tag_block_index bitmap_transforms;
	s_tag_block_index values;
	s_tag_block_index colors;
	s_tag_block_index bitmap_transform_overlays;
	s_tag_block_index value_overlays;
	s_tag_block_index color_overlays;
	s_tag_block_index vertex_shader_constants;
};

struct s_shader_postprocess_level_of_detail
{
	real projected_height_percentage;
	unsigned long available_layer_flags;
	tag_block layers;
	tag_block passes;
	tag_block implementations;
	tag_block bitmaps;
	tag_block bitmap_transforms;
	tag_block values;
	tag_block colors;
	tag_block bitmap_transform_overlays;
	tag_block value_overlays;
	tag_block color_overlays;
	tag_block vertex_shader_constants;
	s_shader_gpu_state gpu_state;
};

struct s_shader_pass_postprocess_extern
{
	byte parameter_index;
	byte extern_index;
};

struct s_shader_pass_postprocess_pixel_shader_fragment
{
	short switch_parameter_index;
	s_tag_block_index permutations;
};

struct s_shader_pass_postprocess_pixel_shader_permutation
{
	short enum_index;
	word flags;
	s_tag_block_index constants;
	s_tag_block_index combiners;
	unsigned long value_parameter_flags;
	unsigned long color_parameter_flags;
};

struct s_shader_pass_postprocess_pixel_shader_constant
{
	byte parameter_index;
	byte combiner_index;
	byte register_index;
	byte component_mask;
	byte value_function;
	byte flags;
};

struct s_shader_pass_postprocess_implementation
{
	s_shader_gpu_state gpu_state;
	s_shader_gpu_state_reference gpu_constant_state;
	s_shader_gpu_state_reference gpu_volatile_state;
	s_shader_gpu_state_reference gpu_default_state;
	tag_reference vertex_shader;
	unsigned long required_value_externs[2];
	unsigned long required_color_externs[2];
	unsigned long required_switch_externs[1];
	byte unknown7e[4];
	tag_block value_externs;
	tag_block color_externs;
	tag_block switch_externs;
	word bitmap_parameter_count;
	byte unknown9c[2];
	D3DPIXELSHADERDEF pixel_shader;
	tag_block pixel_shader_fragments;
	tag_block pixel_shader_permutations;
	tag_block pixel_shader_combiners;
	tag_block pixel_shader_constants;
	unsigned long value_parameter_flags;
	unsigned long color_parameter_flags;
};

#pragma pack(pop)

/* What came before c_shader_submission_interface_new. */
class c_shader_submission_interface
{
public:
	void submit(long shader_index, long level_of_detail_index, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels);
	void signal_object_has_changed();
	void signal_light_has_changed();
	void signal_object_lighting_has_changed();
	void signal_view_has_changed();
	void signal_extern_shader_has_changed(long extern_shader_index);

private:
	void submit_gpu_state(s_shader_gpu_state const *gpu_state, s_shader_gpu_state_reference const *reference);
	void submit_gpu_vertex_constants(s_shader_gpu_state const *gpu_state, s_shader_gpu_state_reference const *reference);
	void submit_shader_vertex_constants();
	void submit_dirty_vn_constants();
	void submit_dirty_cn_constants();
	void submit_extern_texture(long stage, long texture_extern_index, long *res_x, long *res_y);
	void dirty_shader_externs();
	void update_dirty_externs();
	void submit_pixel_shader();
	void submit_dirty_bitmaps();
	void update_shader_parameters();
	void update_shader_overlays();
	real evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period);
	bool build_constant(real_vector4d *constant, long parameter_index, long component_mask, long value_function, long texture_stage_index, bool force);
	void build_pixel_shader_constants();
	void build_pixel_shader();
	real calculate_desired_mipmap_lod(real log_bitmap_dimension);

	long m_pass_definition_index;
	long m_implementation_index;
	long m_shader_index;
	long m_level_of_detail_index;
	long m_extern_shader_index;
	s_shader_postprocess_level_of_detail const *m_shader_level_of_detail;
	s_shader_pass_postprocess_implementation const *m_shader_pass_implementation;
	s_shader_postprocess_implementation const *m_shader_implementation;
	real m_mipmap_scale;
	real m_log_mipmap_scale;
	unsigned long m_dirty_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_dirty_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_dirty_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_active_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_active_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_active_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_changed_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	real m_value_externs[k_shader_value_extern_count];
	real_rgb_color m_color_externs[k_shader_color_extern_count];
	long m_switch_externs[k_shader_switch_extern_count];
	unsigned long m_dirty_value_parameters;
	unsigned long m_dirty_color_parameters;
	unsigned long m_dirty_switch_parameters;
	unsigned long m_dirty_bitmap_parameters;
	real m_value_parameters[64];
	real_rgb_color m_color_parameters[64];
	s_shader_bitmap_state m_bitmap_parameters[64];
	long m_switch_parameters[64];
	s_shader_bitmap_state m_textures[D3DTSS_MAXSTAGES];
	unsigned long m_dirty_textures;
	D3DPIXELSHADERDEF m_pixel_shader;
	bool m_pixel_shader_is_new;
	real_vector4d m_vn_constants[16];
	real_vector4d m_cn_constants[16];
	unsigned long m_dirty_vn_constants;
	unsigned long m_dirty_cn_constants;
};

class c_shader_submission_interface_new
{
public:
	void submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels);
	void signal_object_has_changed();
	void signal_light_has_changed();
	void signal_object_lighting_has_changed();
	void signal_view_has_changed();
	void signal_extern_shader_has_changed(long extern_shader_index);
	void reset();

private:
	void submit_bitmaps(s_tag_block_index const &bitmaps);
	void submit_vertex_constants(s_tag_block_index const &vertex_constants);
	void submit_pixel_constants(s_tag_block_index const &pixel_constants);
	void submit_shader_volatile_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index);
	void submit_shader_volatile_bitmap_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index);
	void submit_volatile_bitmaps(s_tag_block_index const &parameter_references);
	void submit_volatile_pixel_constants(s_tag_block_index const &parameter_references);
	void submit_volatile_vertex_constants(s_tag_block_index const &parameter_references);
	void submit_volatile_render_states(s_tag_block_index const &parameter_references);
	void submit_volatile_texture_states(s_tag_block_index const &parameter_references);
	void submit_render_states(s_tag_block_index const &render_states);
	void submit_texture_states(s_tag_block_index const &texture_states);
	void submit_textures(s_tag_block_index const &textures);
	void submit_dirty_vn_constants();
	void submit_dirty_cn_constants();
	void submit_dirty_pixel_shader_constants();
	void submit_extern_texture(long stage, long texture_extern_index, long *res_x, long *res_y);
	void submit_pass_vertex_constants(s_tag_block_index const &externs);
	void submit_pass_pixel_constants(s_tag_block_index const &externs);
	void submit_pass_render_states(s_tag_block_index const &externs);
	void submit_pass_texture_states(s_tag_block_index const &externs);
	void dirty_shader_externs();
	void update_dirty_externs();
	void submit_pixel_shader();
	void submit_dirty_bitmaps();
	real evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period);
	bool build_extern_constant(real_vector4d *constant, long extern_index, long destination_mask, long texture_stage_index, long value_function);
	bool build_constant(s_shader_postprocess_overlay_new const *overlay, long destination_mask, long value_function, real_vector4d *constant);
	bool build_bitmap_constant(long bitmap_index, long destination_mask, long texture_stage_index, real_vector4d *constant);
	void build_pixel_shader();
	real calculate_desired_mipmap_lod(real log_bitmap_dimension);

	long m_shader_index;
	long m_previous_shader_index;
	long m_extern_shader_index;
	s_shader_postprocess_definition_new const *m_shader_definition;
	s_shader_template_postprocess_definition_new const *m_template_definition;
	s_shader_template_postprocess_level_of_detail_new const *m_template_level_of_detail;
	s_shader_template_postprocess_pass_new const *m_template_pass;
	s_shader_template_postprocess_implementation_new const *m_template_implementation;
	s_shader_pass_postprocess_definition_new const *m_shader_pass_definition;
	s_shader_pass_postprocess_implementation_new const *m_shader_pass_implementation;
	real m_mipmap_scale;
	real m_log_mipmap_scale;
	unsigned long m_dirty_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_dirty_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_dirty_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_active_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_active_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_active_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_changed_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	real m_value_externs[k_shader_value_extern_count];
	real_rgb_color m_color_externs[k_shader_color_extern_count];
	long m_switch_externs[k_shader_switch_extern_count];
	s_shader_bitmap_state m_bitmaps[64];
	s_shader_bitmap_state m_textures[D3DTSS_MAXSTAGES];
	unsigned long m_dirty_textures;
	D3DPIXELSHADERDEF m_pixel_shader;
	bool m_pixel_shader_is_new;
	unsigned long m_dirty_pixel_constants[2];
	char m_fragment_first_stages[16];
	real_vector4d m_vn_constants[16];
	real_vector4d m_cn_constants[16];
	unsigned long m_dirty_vn_constants;
	unsigned long m_dirty_cn_constants;
};

struct s_shader_submit_record_globals
{
	unsigned long layer_flags[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES];
	byte maximum_level_of_detail[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES];
	long submit_count;
	long level_of_detail_counts[k_shader_submit_record_level_of_detail_count];
	long shader_change_count;
	long implementation_change_count;
};

/* Submission indexes the packed pass records in place. */
typedef char t_shader_pass_implementation_layout[sizeof(s_shader_pass_postprocess_implementation_new) == 0x132 ? 1 : -1];
typedef char t_shader_tag_block_index_layout[sizeof(s_tag_block_index) == 2 ? 1 : -1];
typedef char t_pixel_shader_fragment_layout[
	sizeof(s_pixel_shader_fragment) == 4 &&
	offsetof(s_pixel_shader_fragment, switch_parameter_index) == 0 &&
	offsetof(s_pixel_shader_fragment, permutations) == 2 ? 1 : -1];
typedef char t_pixel_shader_permutation_layout[
	sizeof(s_pixel_shader_permutation_new) == 6 &&
	offsetof(s_pixel_shader_permutation_new, enum_index) == 0 &&
	offsetof(s_pixel_shader_permutation_new, flags) == 2 &&
	offsetof(s_pixel_shader_permutation_new, combiners) == 4 ? 1 : -1];
typedef char t_pixel_shader_combiner_layout[
	sizeof(s_pixel_shader_combiner) == 0x20 &&
	offsetof(s_pixel_shader_combiner, rgb_inputs) == 0 &&
	offsetof(s_pixel_shader_combiner, rgb_outputs) == 4 &&
	offsetof(s_pixel_shader_combiner, alpha_inputs) == 8 &&
	offsetof(s_pixel_shader_combiner, alpha_outputs) == 0xC &&
	offsetof(s_pixel_shader_combiner, constant0) == 0x10 &&
	offsetof(s_pixel_shader_combiner, constant1) == 0x14 ? 1 : -1];

/* A pass with no fragments supplies the complete Direct3D pixel program. */
typedef char t_shader_pass_pixel_shader_layout[
	offsetof(s_shader_pass_postprocess_implementation_new, pixel_shader) == 6 &&
	offsetof(s_shader_pass_postprocess_implementation_new, ps_fragments) == 0xF6 &&
	offsetof(s_shader_pass_postprocess_implementation_new, ps_permutations) == 0xF8 &&
	offsetof(s_shader_pass_postprocess_implementation_new, ps_combiners) == 0xFA ? 1 : -1];
typedef char t_shader_pixel_program_layout[
	sizeof(D3DPIXELSHADERDEF) == 0xF0 &&
	offsetof(D3DPIXELSHADERDEF, PSCombinerCount) == 0xD4 &&
	offsetof(D3DPIXELSHADERDEF, PSTextureModes) == 0xD8 &&
	offsetof(D3DPIXELSHADERDEF, PSDotMapping) == 0xDC &&
	offsetof(D3DPIXELSHADERDEF, PSInputTexture) == 0xE0 ? 1 : -1];

/* ---------- prototypes */

static long shader_level_of_detail_get_pass_old(s_shader_postprocess_level_of_detail const *shader_level_of_detail, long layer_index, long pass_index);
static s_shader_postprocess_implementation const *shader_level_of_detail_get_implementation_old(s_shader_postprocess_level_of_detail const *shader_level_of_detail, long layer_index, long pass_index, long implementation_index);
static void rasterizer_shader_submit_profile_mode(long profile_mode, long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, long lod_screen_pixels);

/* ---------- globals */

static s_shader_submit_record_globals shader_submit_record_globals;

static s_state_constant render_state_constants[k_state_constant_render_state_count] =
{
	{ D3DRS_BLENDCOLOR, 0, _state_constant_parameter_type_color },
	{ D3DRS_BLENDCOLOR, 1, _state_constant_parameter_type_color },
	{ D3DRS_ALPHAREF, 2, _state_constant_parameter_type_long },
	{ D3DRS_POLYGONOFFSETZSLOPESCALE, 3, _state_constant_parameter_type_real },
	{ D3DRS_POLYGONOFFSETZOFFSET, 4, _state_constant_parameter_type_real },
	{ D3DRS_LINEWIDTH, 5, _state_constant_parameter_type_real },
	{ D3DRS_FOGCOLOR, 6, _state_constant_parameter_type_color }
};

static s_state_constant texture_state_constants[k_state_constant_texture_state_count] =
{
	{ D3DTSS_MIPMAPLODBIAS, 0, _state_constant_parameter_type_real },
	{ D3DTSS_COLORKEYCOLOR, 1, _state_constant_parameter_type_color },
	{ D3DTSS_BORDERCOLOR, 2, _state_constant_parameter_type_color },
	{ D3DTSS_BORDERCOLOR, 3, _state_constant_parameter_type_color },
	{ D3DTSS_BUMPENVMAT00, 4, _state_constant_parameter_type_real },
	{ D3DTSS_BUMPENVMAT01, 5, _state_constant_parameter_type_real },
	{ D3DTSS_BUMPENVMAT10, 6, _state_constant_parameter_type_real },
	{ D3DTSS_BUMPENVMAT11, 7, _state_constant_parameter_type_real },
	{ D3DTSS_BUMPENVLSCALE, 8, _state_constant_parameter_type_real },
	{ D3DTSS_BUMPENVLOFFSET, 9, _state_constant_parameter_type_real }
};

/* The parts of a color that a component mask writes to. */
static unsigned long component_masks[k_shader_component_mask_count] =
{
	0x00ff0000,
	0x0000ff00,
	0x000000ff,
	0xff000000,
	0x00ffffff,
	0x00ff0000,
	0x0000ff00,
	0x000000ff,
	0xff000000,
	0x00ffff00,
	0xff0000ff,
	0x00ffff00,
	0xff0000ff,
	0xffffffff,
	0xffffff00,
	0xffffff00,
	0x00ffffff,
	0x00ffffff,
	0xffffffff,
	0xffffffff,
	0xffffffff
};

static long shader_submit_record_frame_index = NONE;

/* The two larger sizes use integer division and both give zero. */
static long const shader_level_of_detail_bias_scales[k_shader_level_of_detail_bias_count] = { 1, 1 / 4, 1 / 2, 2, 4, 0 };

enum
{
	_shader_level_of_detail_bias_cinematic = k_shader_level_of_detail_bias_count,
	k_shader_level_of_detail_bias_count_with_cinematic
};

static bool shader_submit_initialize_pending = true;
static profile_section rasterizer_shader_submit_initialize_profile = { "rasterizer_shader_submit_initialize", NONE, true };
static profile_section rasterizer_shader_submit_profile = { "rasterizer_shader_submit", NONE, true };

static pixel32 pass_count_colors[] = { 0xFF000000, 0xFF00FF00, 0xFF80FF00, 0xFFFFFF00, 0xFFFF8000, 0xFFFF0000 };
static pixel32 level_of_detail_colors[] = { 0xFFFF0000, 0xFFFF8000, 0xFFFFFF00, 0xFF00FF00 };

c_shader_submission_interface_new g_shader_submit_interface;
static real window_level_of_detail_scales[k_shader_level_of_detail_bias_count_with_cinematic];

/* ---------- inline code */

inline void c_shader_submission_interface_new::reset()
{
	if (m_shader_pass_implementation != NULL)
	{
#ifdef OPENH2_NATIVE
		/* port: a rejected pass can only restore defaults inside its loaded state table. */
		s_tag_block_index const &states = m_shader_pass_implementation->default_render_states;
		if (states.count && m_shader_pass_definition &&
			cache_file_tag_block_valid<s_render_state>(m_shader_pass_definition->render_states) &&
			states.start_index + states.count <= m_shader_pass_definition->render_states.count)
			submit_render_states(states);
#else
		submit_render_states(m_shader_pass_implementation->default_render_states);
#endif
	}

	m_shader_index = NONE;
	m_shader_definition = NULL;
	m_template_definition = NULL;
	m_template_level_of_detail = NULL;
	m_template_pass = NULL;
	m_template_implementation = NULL;
	m_shader_pass_definition = NULL;
	m_shader_pass_implementation = NULL;
	csmemset(m_dirty_switch_externs, NONE, sizeof(m_dirty_switch_externs));

	for (long i = 0; i < NUMBEROF(m_textures); i++)
	{
		m_textures[i].bitmap_group_index = NONE;
		m_textures[i].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
	}
}

/* ---------- code */

void record_shader_submit_info(
	long shader_index,
	long layer_index,
	long level_of_detail,
	bool shader_changed,
	bool implementation_changed)
{
	if (shader_submit_record_frame_index == NONE)
	{
		shader_submit_record_frame_index = render_globals.frame_index;
		csmemset(&shader_submit_record_globals, 0, sizeof(shader_submit_record_globals));
		csmemset(shader_submit_record_globals.maximum_level_of_detail, k_shader_submit_record_level_of_detail_count, sizeof(shader_submit_record_globals.maximum_level_of_detail));
		if (shader_submit_record_globals_active_verbose)
		{
			error(_error_silent, "");
			error(_error_silent, "Shader submit verbose report. Shaders submitted:");
		}
	}

	if (shader_submit_record_frame_index == render_globals.frame_index)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(shader_index);

		match_assert(THIS_FILE, 322, absolute_index>=0 && absolute_index<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);

		SET_FLAG(shader_submit_record_globals.layer_flags[absolute_index], layer_index, true);
		shader_submit_record_globals.maximum_level_of_detail[absolute_index] = (byte)MIN(level_of_detail, shader_submit_record_globals.maximum_level_of_detail[absolute_index]);
		if (shader_submit_record_globals_active_verbose)
		{
			error(_error_silent, "add sh %d %s, layer %d", shader_index, tag_get_name(shader_index), layer_index);
		}

		shader_submit_record_globals.level_of_detail_counts[PIN(level_of_detail, 0, k_shader_submit_record_level_of_detail_count - 1)]++;
		shader_submit_record_globals.implementation_change_count += implementation_changed ? 1 : 0;
		shader_submit_record_globals.shader_change_count += shader_changed ? 1 : 0;
		shader_submit_record_globals.submit_count++;
	}
	else
	{
		tag_iterator iterator;

		shader_submit_record_globals.submit_count = PIN(shader_submit_record_globals.submit_count, 1, MAXIMUM_SHADER_SUBMITS_PER_FRAME);
		error(_error_silent, "");
		error(_error_silent, "");
		error(_error_silent, "Shader frame report summary frame %d:", shader_submit_record_frame_index);
		error(_error_silent, "");
		error(_error_silent, " total shader submits: %d. lods H:%d, %d, %d, L:%d",
			shader_submit_record_globals.submit_count,
			shader_submit_record_globals.level_of_detail_counts[0],
			shader_submit_record_globals.level_of_detail_counts[1],
			shader_submit_record_globals.level_of_detail_counts[2],
			shader_submit_record_globals.level_of_detail_counts[3]);
		error(_error_silent, " Shader changes (cheap) %d, implementation changes (expensive) %d",
			shader_submit_record_globals.shader_change_count,
			shader_submit_record_globals.implementation_change_count);
		error(_error_silent, " shader reuse .%.2f  implementation reuse .%.2f",
			(real)(shader_submit_record_globals.submit_count - shader_submit_record_globals.shader_change_count) / shader_submit_record_globals.submit_count * 100.0f,
			(real)(shader_submit_record_globals.submit_count - shader_submit_record_globals.implementation_change_count) / shader_submit_record_globals.submit_count * 100.0f);

		tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);
		while (tag_iterator_next(&iterator) != NONE)
		{
			long absolute_index = iterator.data_iterator.get_absolute_index();

			match_assert(THIS_FILE, 360, absolute_index>=0 && absolute_index<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);

			if (shader_submit_record_globals.layer_flags[absolute_index] != 0)
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, iterator.data_iterator.get_index());

				error(_error_silent, "%d %s max lod %d: ",
					iterator.data_iterator.get_index(),
					tag_get_name(iterator.data_iterator.get_index()),
					shader_submit_record_globals.maximum_level_of_detail[absolute_index]);
				error(_error_silent, "    template %s", shader->shader_template.index != NONE ? tag_get_name(shader->shader_template.index) : "<unknown>");
				for (long layer = 0; layer < k_number_of_render_layers; layer++)
				{
					if (shader_submit_record_globals.layer_flags[absolute_index] & FLAG(layer))
					{
						error(_error_silent, "  %s ", g_render_layer_names[layer]);
					}
				}

				error(_error_silent, "");
			}
		}

		shader_submit_record_frame_index = NONE;
		shader_submit_record_globals_active = false;
		shader_submit_record_globals_active_verbose = false;
	}
}

inline s_shader_postprocess_level_of_detail const *shader_get_level_of_detail_old(
	long shader_index,
	long level_of_detail)
{
	s_shader_postprocess_definition_new const *postprocess_definition = shader_postprocess_definition_get(shader_index);

	return TAG_BLOCK_GET_ELEMENT(&postprocess_definition->old_levels_of_detail, level_of_detail, s_shader_postprocess_level_of_detail);
}

void c_shader_submission_interface::submit(
	long shader_index,
	long level_of_detail_index,
	long layer_index,
	long pass_index,
	long implementation_index,
	real lod_screen_pixels)
{
	m_shader_level_of_detail = shader_get_level_of_detail_old(shader_index, level_of_detail_index);

	long pass_definition_index = shader_level_of_detail_get_pass_old(m_shader_level_of_detail, layer_index, pass_index);
	bool implementation_changed = pass_definition_index != m_pass_definition_index || implementation_index != m_implementation_index;
	bool shader_changed = shader_index != m_shader_index || level_of_detail_index != m_level_of_detail_index;

	implementation_changed = implementation_changed || rasterizer_debug_options.shader_submit_unified_super_safe;
	shader_changed = shader_changed || rasterizer_debug_options.shader_submit_unified_safe;

	if (rasterizer_debug_options.shader_submit_force_extern_refresh)
	{
		csmemset(m_dirty_value_externs, NONE, sizeof(m_dirty_value_externs));
		csmemset(m_dirty_color_externs, NONE, sizeof(m_dirty_color_externs));
		csmemset(m_dirty_switch_externs, NONE, sizeof(m_dirty_switch_externs));
	}

	if (shader_submit_record_globals_active || shader_submit_record_globals_active_verbose)
	{
		shader_submit_record_globals_active = true;
		record_shader_submit_info(shader_index, layer_index, level_of_detail_index, shader_changed, implementation_changed);
	}

	if (shader_changed)
	{
		rasterizer_profile_increment_shader_changes();
	}

	m_mipmap_scale = lod_screen_pixels > 0.0f ? 1.0f / lod_screen_pixels : 100000.0f;
	m_log_mipmap_scale = log(m_mipmap_scale) * k_natural_log_2;
	csmemset(m_changed_switch_externs, 0, sizeof(m_changed_switch_externs));
	m_dirty_value_parameters = 0;
	m_dirty_color_parameters = 0;
	m_dirty_switch_parameters = 0;
	m_dirty_bitmap_parameters = 0;
	m_pixel_shader_is_new = false;

	if (implementation_changed)
	{
		if (m_shader_pass_implementation != NULL)
		{
			submit_gpu_state(&m_shader_pass_implementation->gpu_state, &m_shader_pass_implementation->gpu_default_state);
		}

		s_shader_pass const *shader_pass = (s_shader_pass const *)tag_get(SHADER_PASS_DEFINITION_TAG, pass_definition_index);
		s_shader_pass_postprocess_definition_new const *postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

		m_shader_pass_implementation = TAG_BLOCK_GET_ELEMENT(&postprocess_definition->old_implementations, implementation_index, s_shader_pass_postprocess_implementation);
		csmemcpy(m_active_value_externs, m_shader_pass_implementation->required_value_externs, sizeof(m_active_value_externs));
		csmemcpy(m_active_color_externs, m_shader_pass_implementation->required_color_externs, sizeof(m_active_color_externs));
		csmemcpy(m_active_switch_externs, m_shader_pass_implementation->required_switch_externs, sizeof(m_active_switch_externs));
		rasterizer_profile_insert_marker("implementation changed", global_real_argb_white);
	}

	if (implementation_changed || shader_changed)
	{
		m_shader_implementation = shader_level_of_detail_get_implementation_old(m_shader_level_of_detail, layer_index, pass_index, implementation_index);
		m_dirty_textures = 0;
		m_dirty_bitmap_parameters = NONE;
		for (long bitmap_index = 0; bitmap_index < m_shader_pass_implementation->bitmap_parameter_count; bitmap_index++)
		{
			m_bitmap_parameters[bitmap_index].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
			m_bitmap_parameters[bitmap_index].width = 1;
			m_bitmap_parameters[bitmap_index].height = 1;
			csmemset(m_bitmap_parameters[bitmap_index].transform, 0, sizeof(m_bitmap_parameters[bitmap_index].transform));
		}

		dirty_shader_externs();
		update_shader_parameters();
		if (shader_changed)
		{
			rasterizer_profile_insert_marker("shader changed", global_real_argb_white);
		}
	}

	update_dirty_externs();
	update_shader_overlays();

	if (m_shader_pass_implementation->pixel_shader_fragments.count == 0)
	{
		if (implementation_changed)
		{
			m_pixel_shader = m_shader_pass_implementation->pixel_shader;
			m_pixel_shader_is_new = true;
		}
	}
	else if (implementation_changed || (m_active_switch_externs[0] & m_changed_switch_externs[0]))
	{
		build_pixel_shader();
		m_pixel_shader_is_new = true;
	}

	if (implementation_changed)
	{
		submit_gpu_state(&m_shader_pass_implementation->gpu_state, &m_shader_pass_implementation->gpu_constant_state);
	}

	if (implementation_changed || shader_changed)
	{
		submit_gpu_state(&m_shader_level_of_detail->gpu_state, &m_shader_implementation->gpu_constant_state);
	}

	submit_gpu_state(&m_shader_pass_implementation->gpu_state, &m_shader_pass_implementation->gpu_volatile_state);
	submit_gpu_state(&m_shader_level_of_detail->gpu_state, &m_shader_implementation->gpu_volatile_state);

	if (implementation_changed)
	{
		submit_gpu_vertex_constants(&m_shader_pass_implementation->gpu_state, &m_shader_pass_implementation->gpu_constant_state);
	}

	if (implementation_changed || shader_changed)
	{
		submit_gpu_vertex_constants(&m_shader_level_of_detail->gpu_state, &m_shader_implementation->gpu_constant_state);
		submit_shader_vertex_constants();
	}

	submit_gpu_vertex_constants(&m_shader_pass_implementation->gpu_state, &m_shader_pass_implementation->gpu_volatile_state);
	submit_gpu_vertex_constants(&m_shader_level_of_detail->gpu_state, &m_shader_implementation->gpu_volatile_state);
	submit_dirty_vn_constants();
	submit_dirty_cn_constants();
	submit_dirty_bitmaps();
	rasterizer_synchronize_textures();
	build_pixel_shader_constants();
	if (m_pixel_shader_is_new)
	{
		submit_pixel_shader();
		m_pixel_shader_is_new = false;
	}

	m_pass_definition_index = pass_definition_index;
	m_implementation_index = implementation_index;
	m_shader_index = shader_index;
	m_level_of_detail_index = level_of_detail_index;

	if (global_rasterizer_state.light.valid)
	{
		char string[256];

		csnzprintf(string, sizeof(string), "(%d) %s", implementation_index, tag_name_strip_path(tag_get_name(pass_definition_index)));
		rasterizer_debug_string_append(string);
	}
}

void c_shader_submission_interface::submit_gpu_state(
	s_shader_gpu_state const *gpu_state,
	s_shader_gpu_state_reference const *reference)
{
	s_render_state const *render_states = (s_render_state const *)gpu_state->render_states.address + reference->render_states.start_index;
	for (long render_state_index = 0; render_state_index < reference->render_states.count; render_state_index++)
	{
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)render_states->state_index, render_states->value);
		render_states++;
	}

	s_shader_gpu_texture_stage_state const *texture_stage_states = (s_shader_gpu_texture_stage_state const *)gpu_state->texture_stage_states.address + reference->texture_stage_states.start_index;
	for (long texture_stage_state_index = 0; texture_stage_state_index < reference->texture_stage_states.count; texture_stage_state_index++)
	{
		D3DDevice::SetTextureStageState(texture_stage_states->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)texture_stage_states->state, texture_stage_states->value);
		texture_stage_states++;
	}

	s_shader_gpu_render_state_parameter const *render_state_parameters = (s_shader_gpu_render_state_parameter const *)gpu_state->render_state_parameters.address + reference->render_state_parameters.start_index;
	for (long render_state_parameter_index = 0; render_state_parameter_index < reference->render_state_parameters.count; render_state_parameter_index++)
	{
		s_state_constant const *state_constant = &render_state_constants[render_state_parameters->state_index];

		match_assert(THIS_FILE, 592, state_constant->state_index==render_state_parameters->state_index);

		if (render_state_parameters->parameter_type == _shader_parameter_type_value)
		{
			if (state_constant->parameter_type == _state_constant_parameter_type_real)
			{
				D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, *(unsigned long const *)&m_value_parameters[render_state_parameters->parameter_index]);
			}
			else if (state_constant->parameter_type == _state_constant_parameter_type_color)
			{
				unsigned long alpha_color = real_alpha_to_pixel32(m_value_parameters[render_state_parameters->parameter_index]);
				unsigned long current_color;

				D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &current_color);
				D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(alpha_color, current_color));
			}
			else
			{
				D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, real_to_long_round(m_value_parameters[render_state_parameters->parameter_index]));
			}
		}
		else
		{
			unsigned long color;
			unsigned long current_color;

			match_assert(THIS_FILE, 616, render_state_parameters->parameter_type==_shader_parameter_type_color);
			match_assert(THIS_FILE, 617, state_constant->parameter_type==_state_constant_parameter_type_color);

			color = real_rgb_color_to_pixel32(&m_color_parameters[render_state_parameters->parameter_index]);
			D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &current_color);
			D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(current_color, color));
		}

		render_state_parameters++;
	}

	s_shader_gpu_texture_stage_state_parameter const *texture_stage_state_parameters = (s_shader_gpu_texture_stage_state_parameter const *)gpu_state->texture_stage_state_parameters.address + reference->texture_stage_state_parameters.start_index;
	for (long texture_stage_state_parameter_index = 0; texture_stage_state_parameter_index < reference->texture_stage_state_parameters.count; texture_stage_state_parameter_index++)
	{
		s_state_constant const *state_constant = &texture_state_constants[texture_stage_state_parameters->state_index];

		match_assert(THIS_FILE, 635, state_constant->state_index==texture_stage_state_parameters->state_index);

		if (texture_stage_state_parameters->parameter_type == _shader_parameter_type_value)
		{
			if (state_constant->parameter_type == _state_constant_parameter_type_real)
			{
				D3DDevice::SetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, *(unsigned long const *)&m_value_parameters[texture_stage_state_parameters->parameter_index]);
			}
			else if (state_constant->parameter_type == _state_constant_parameter_type_color)
			{
				unsigned long alpha_color = real_alpha_to_pixel32(m_value_parameters[texture_stage_state_parameters->parameter_index]);
				unsigned long current_color;

				D3DDevice::GetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &current_color);
				D3DDevice::SetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(alpha_color, current_color));
			}
			else
			{
				D3DDevice::SetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, real_to_long_round(m_value_parameters[texture_stage_state_parameters->parameter_index]));
			}
		}
		else
		{
			unsigned long color;
			unsigned long current_color;

			match_assert(THIS_FILE, 659, texture_stage_state_parameters->parameter_type==_shader_parameter_type_color);
			match_assert(THIS_FILE, 660, state_constant->parameter_type==_state_constant_parameter_type_color);

			color = real_rgb_color_to_pixel32(&m_color_parameters[texture_stage_state_parameters->parameter_index]);
			D3DDevice::GetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &current_color);
			D3DDevice::SetTextureStageState(texture_stage_state_parameters->texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(current_color, color));
		}

		texture_stage_state_parameters++;
	}

	s_shader_gpu_texture const *textures = (s_shader_gpu_texture const *)gpu_state->textures.address + reference->textures.start_index;
	for (long texture_index = 0; texture_index < reference->textures.count; texture_index++)
	{
		if (textures->bitmap_parameter_index != NONE)
		{
			m_textures[textures->texture_stage_index] = m_bitmap_parameters[textures->bitmap_parameter_index];

			if (textures->flags & FLAG(_shader_pass_texture_linear_dimensions_bit) && m_bitmap_parameters[textures->bitmap_parameter_index].bitmap_group_index != NONE)
			{
				bitmap_group const *group = bitmap_group_get(m_bitmap_parameters[textures->bitmap_parameter_index].bitmap_group_index);

				if (group->bitmaps.count > m_bitmap_parameters[textures->bitmap_parameter_index].bitmap_index)
				{
					bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, real_to_long_floor(m_bitmap_parameters[textures->bitmap_parameter_index].bitmap_index), bitmap_data);

					if (bitmap->flags & FLAG(_bitmap_linear_bit))
					{
						m_bitmap_parameters[textures->bitmap_parameter_index].width = bitmap->width;
						m_bitmap_parameters[textures->bitmap_parameter_index].height = bitmap->height;
					}
				}
			}

			SET_FLAG(m_dirty_textures, textures->texture_stage_index, true);
		}
		else
		{
			switch (textures->texture_extern_index)
			{
			case _shader_texture_extern_none:
				m_textures[textures->texture_stage_index].bitmap_group_index = NONE;
				break;

			case _shader_texture_extern_lightmap:
				if (rasterizer_lightmaps_available() && global_rasterizer_state.lightmap_bitmap_index != NONE)
				{
					structure_lightmap const *lightmap = global_structure_lightmap_get();
					structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

					if (m_textures[textures->texture_stage_index].bitmap_group_index != lightmap_group->bitmap_group.index ||
						m_textures[textures->texture_stage_index].bitmap_index != global_rasterizer_state.lightmap_bitmap_index)
					{
						bitmap_group const *group = bitmap_group_get(lightmap_group->bitmap_group.index);
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, global_rasterizer_state.lightmap_bitmap_index, bitmap_data);

						m_textures[textures->texture_stage_index].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
						m_textures[textures->texture_stage_index].bitmap_group_index = lightmap_group->bitmap_group.index;
						m_textures[textures->texture_stage_index].bitmap_index = (real)global_rasterizer_state.lightmap_bitmap_index;
						m_textures[textures->texture_stage_index].log_bitmap_dimension = log((real)MAX(bitmap->width, bitmap->height)) * k_natural_log_2;
					}

					SET_FLAG(m_dirty_textures, textures->texture_stage_index, true);
				}
				else
				{
					m_textures[textures->texture_stage_index].bitmap_group_index = global_rasterizer_data->default_textures[_bitmap_type_2d].index;
					SET_FLAG(m_dirty_textures, textures->texture_stage_index, true);
				}
				break;

			default:
				m_textures[textures->texture_stage_index].bitmap_group_index = NONE;
				submit_extern_texture(textures->texture_stage_index, textures->texture_extern_index, &m_textures[textures->texture_stage_index].width, &m_textures[textures->texture_stage_index].height);
				break;
			}
		}

		textures++;
	}
}

void c_shader_submission_interface::submit_gpu_vertex_constants(
	s_shader_gpu_state const *gpu_state,
	s_shader_gpu_state_reference const *reference)
{
	s_shader_gpu_vertex_constant const *vn_constants = (s_shader_gpu_vertex_constant const *)gpu_state->vn_constants.address + reference->vn_constants.start_index;
	for (long vn_constant_index = 0; vn_constant_index < reference->vn_constants.count; vn_constant_index++)
	{
		if (build_constant(&m_vn_constants[vn_constants->constant_index], vn_constants->parameter_index, vn_constants->component_mask, _shader_value_function_identity, vn_constants->texture_stage_index, false))
		{
			m_dirty_vn_constants |= FLAG(vn_constants->constant_index);
		}

		vn_constants++;
	}

	s_shader_gpu_vertex_constant const *cn_constants = (s_shader_gpu_vertex_constant const *)gpu_state->cn_constants.address + reference->cn_constants.start_index;
	for (long cn_constant_index = 0; cn_constant_index < reference->cn_constants.count; cn_constant_index++)
	{
		if (build_constant(&m_cn_constants[cn_constants->constant_index], cn_constants->parameter_index, cn_constants->component_mask, _shader_value_function_identity, cn_constants->texture_stage_index, false))
		{
			m_dirty_cn_constants |= FLAG(cn_constants->constant_index);
		}

		cn_constants++;
	}
}

void c_shader_submission_interface::submit_shader_vertex_constants()
{
	s_shader_postprocess_vertex_shader_constant const *vertex_shader_constants = (s_shader_postprocess_vertex_shader_constant const *)m_shader_level_of_detail->vertex_shader_constants.address;

	vertex_shader_constants += m_shader_implementation->vertex_shader_constants.start_index;
	for (long constant_index = 0; constant_index < m_shader_implementation->vertex_shader_constants.count; constant_index++)
	{
		if (vertex_shader_constants->constant_bank == 0)
		{
			D3DDevice::SetVertexData4f(vertex_shader_constants->constant_index, vertex_shader_constants->value.i, vertex_shader_constants->value.j, vertex_shader_constants->value.k, vertex_shader_constants->value.l);
		}
		else
		{
			D3DDevice::SetVertexShaderConstantFast(vertex_shader_constants->constant_index + k_first_cn_constant, &vertex_shader_constants->value, 1);
		}

		vertex_shader_constants++;
	}
}

void c_shader_submission_interface::submit_dirty_vn_constants()
{
	unsigned long dirty_constants = m_dirty_vn_constants;

	while (dirty_constants != 0)
	{
		long constant_index = least_significant_bit(dirty_constants);

		D3DDevice::SetVertexData4f(constant_index, m_vn_constants[constant_index].i, m_vn_constants[constant_index].j, m_vn_constants[constant_index].k, m_vn_constants[constant_index].l);
		SET_FLAG(dirty_constants, constant_index, false);
		SET_FLAG(m_dirty_vn_constants, constant_index, false);
	}
}

void c_shader_submission_interface::submit_dirty_cn_constants()
{
	unsigned long dirty_constants = m_dirty_cn_constants;

	while (dirty_constants != 0)
	{
		long constant_index = least_significant_bit(dirty_constants);

		D3DDevice::SetVertexShaderConstantFast(constant_index + k_first_cn_constant, &m_cn_constants[constant_index], 1);
		SET_FLAG(dirty_constants, constant_index, false);
		SET_FLAG(m_dirty_cn_constants, constant_index, false);
	}
}

void c_shader_submission_interface::submit_extern_texture(
	long stage,
	long texture_extern_index,
	long *res_x,
	long *res_y)
{
	match_assert(THIS_FILE, 862, res_x && res_y);

	*res_x = 1;
	*res_y = 1;

	switch (texture_extern_index)
	{
	case _shader_texture_extern_vector_normalization:
		rasterizer_set_texture_direct((short)stage, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
		break;

	case _shader_texture_extern_bump_accumulation:
		match_vwarn(THIS_FILE, 872, true, "tag illegally accessing bump accumulation");
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_texture_accumulate, 0);
		break;

	case _shader_texture_extern_target_texture_accumulate:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_texture_accumulate, 0);
		rasterizer_target_get_resolution(_rasterizer_target_texture_accumulate, res_x, res_y);
		break;

	case _shader_texture_extern_utility_buffer:
		match_vwarn(THIS_FILE, 882, false, "shader uses utility buffer but it no longer exists");
		rasterizer_submit_texture(stage, NULL);
		break;

	case _shader_texture_extern_target_frame_buffer:
		rasterizer_set_target_as_texture((short)stage, (short)global_rasterizer_state.rasterizer_target, 0);
		rasterizer_target_get_resolution(global_rasterizer_state.rasterizer_target, res_x, res_y);
		break;

	case _shader_texture_extern_target_z:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_z, 0);
		rasterizer_target_get_resolution(_rasterizer_target_z, res_x, res_y);
		break;

	case _shader_texture_extern_light_falloff:
		rasterizer_set_texture_direct((short)stage, global_rasterizer_data->light_falloff.index, 0, 0.0f);
		break;

	case _shader_texture_extern_light_gel:
		if (!light_type_is_spherical(global_rasterizer_state.light.type) && global_rasterizer_state.light.definition != NULL)
		{
			if (global_rasterizer_state.light.definition->flags & FLAG(_light_texture_camera_gel_bit))
			{
				submit_extern_texture(stage, _shader_texture_extern_texture_camera, res_x, res_y);
			}
			else if (global_rasterizer_state.light.definition->shader.index != NONE && !global_rasterizer_state.light_rendering_shader)
			{
				rasterizer_set_target_as_texture((short)stage, _rasterizer_target_auxiliary1, 0);
			}
			else
			{
				rasterizer_set_texture((short)stage, _bitmap_type_2d, _bitmap_usage_multiplicative, stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE, 0, 0.0f);
			}
		}
		else
		{
			static bool warned = false;

			if (!warned)
			{
				match_vwarn(THIS_FILE, 930, false, "spherical light using gel texture extern! (or no light def?)");
				error(_error_silent, "WARNING spherical light using gel texture extern! (or no light def?)");
				warned = true;
			}

			rasterizer_set_texture((short)stage, _bitmap_type_2d, _bitmap_usage_multiplicative, NONE, 0, 0.0f);
		}
		break;

	case _shader_texture_extern_light_falloff_or_gel:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			rasterizer_set_texture_direct((short)stage, global_rasterizer_data->light_falloff.index, 0, 0.0f);
		}
		else
		{
			rasterizer_set_texture((short)stage, _bitmap_type_2d, _bitmap_usage_multiplicative, stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE, 0, 0.0f);
		}
		break;

	case _shader_texture_extern_shadow_buffer:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_shadow_buffer, 0);
		rasterizer_target_get_resolution(_rasterizer_target_shadow_buffer, res_x, res_y);
		break;

	case _shader_texture_extern_target_shadow:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_shadow_primary, 0);
		rasterizer_target_get_resolution(_rasterizer_target_shadow_primary, res_x, res_y);
		break;

	case _shader_texture_extern_gradient_separate:
		rasterizer_set_texture_direct((short)stage, global_rasterizer_data->gradients.index, rasterizer_debug_options.linear_gradients ? 2 : 0, 0.0f);
		break;

	case _shader_texture_extern_gradient_product:
		rasterizer_set_texture_direct((short)stage, global_rasterizer_data->gradients.index, rasterizer_debug_options.linear_gradients ? 3 : 1, 0.0f);
		break;

	case _shader_texture_extern_hud_bitmap:
		rasterizer_set_texture_direct((short)stage, new_hud_global_shader_data.bitmap_group_index, (short)new_hud_global_shader_data.bitmap_index, 0.0f);
		if (new_hud_global_shader_data.bitmap_group_index != NONE)
		{
			bitmap_group const *group = bitmap_group_get(new_hud_global_shader_data.bitmap_group_index);

			if (IN_RANGE(new_hud_global_shader_data.bitmap_index, 0, group->bitmaps.count - 1))
			{
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, new_hud_global_shader_data.bitmap_index, bitmap_data);

				*res_x = bitmap->width;
				*res_y = bitmap->height;
			}
		}
		break;

	case _shader_texture_extern_active_camo:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_active_camo, 0);
		rasterizer_target_get_resolution(_rasterizer_target_active_camo, res_x, res_y);
		break;

	case _shader_texture_extern_texture_camera:
	{
		long rasterizer_target = NONE;

		if (!global_window_parameters.is_texture_camera)
		{
			rasterizer_target = render_texture_camera_get_target();
		}

		if (rasterizer_target != NONE)
		{
			rasterizer_set_target_as_texture((short)stage, (short)rasterizer_target, 0);
			rasterizer_target_get_resolution(rasterizer_target, res_x, res_y);
		}
		else
		{
			rasterizer_set_texture_direct((short)stage, global_rasterizer_data->default_textures[_bitmap_type_2d].index, 0, 0.0f);
		}
		break;
	}

	case _shader_texture_extern_water_reflection:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_water_reflection, 0);
		rasterizer_target_get_resolution(_rasterizer_target_water_reflection, res_x, res_y);
		break;

	case _shader_texture_extern_water_refraction:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_water_refraction, 0);
		rasterizer_target_get_resolution(_rasterizer_target_water_refraction, res_x, res_y);
		break;

	case _shader_texture_extern_auxiliary1:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_auxiliary1, 0);
		rasterizer_target_get_resolution(_rasterizer_target_auxiliary1, res_x, res_y);
		break;

	case _shader_texture_extern_auxiliary2:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_sun_glow_secondary, 0);
		rasterizer_target_get_resolution(_rasterizer_target_sun_glow_secondary, res_x, res_y);
		break;

	case _shader_texture_extern_particle_distortion:
		rasterizer_set_target_as_texture((short)stage, _rasterizer_target_particle_distortion, 0);
		rasterizer_target_get_resolution(_rasterizer_target_particle_distortion, res_x, res_y);
		break;

	case _shader_texture_extern_convolution1:
	case _shader_texture_extern_convolution2:
	{
		long convolution_target_index = texture_extern_index - _shader_texture_extern_convolution1;
		long convolution_target = global_rasterizer_state.convolution_targets[convolution_target_index];

		match_assert(THIS_FILE, 1066, IN_RANGE(convolution_target_index, 0, 1));

		if (convolution_target == _rasterizer_target_convolution0 ||
			convolution_target == _rasterizer_target_convolution1 ||
			convolution_target == _rasterizer_target_convolution2)
		{
			rasterizer_set_target_as_texture((short)stage, (short)convolution_target, 0);
			rasterizer_target_get_resolution(convolution_target, res_x, res_y);
		}
		else
		{
			rasterizer_set_target_as_texture((short)stage, _rasterizer_target_texture_accumulate, 0);
		}
		break;
	}

	case _shader_texture_extern_active_camo_bump:
	{
		match_assert(THIS_FILE, 1084, m_extern_shader_index!=NONE);

		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, m_extern_shader_index);
		s_shader_postprocess_definition_new const *shader_postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
		long bitmap_index = shader_postprocess_definition->get_bitmap_property(_shader_bitmap_property_active_camo_bump_map)->bitmap_index;

		if (bitmap_index == NONE)
		{
			shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, global_rasterizer_data->default_shader.index);
			shader_postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
			bitmap_index = shader_postprocess_definition->get_bitmap_property(_shader_bitmap_property_active_camo_bump_map)->bitmap_index;
		}

		match_assert(THIS_FILE, 1095, bitmap_index!=NONE);

		rasterizer_set_texture_direct((short)stage, shader_postprocess_definition->get_bitmap(bitmap_index)->bitmap_group_index, (short)shader_postprocess_definition->get_bitmap(bitmap_index)->bitmap_index, 0.0f);
		break;
	}

	case _shader_texture_extern_first_person_scope:
		if (global_rasterizer_state.first_person)
		{
			rasterizer_set_target_as_texture((short)stage, _rasterizer_target_sun_glow_primary, 0);
			rasterizer_target_get_resolution(_rasterizer_target_sun_glow_primary, res_x, res_y);
		}
		else
		{
			rasterizer_set_texture((short)stage, _bitmap_type_2d, _bitmap_usage_additive, NONE, 0, 0.0f);
			*res_x = 4;
			*res_y = 4;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 1120);
	}
}

void c_shader_submission_interface::signal_object_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_object_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_object_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_object_switch_externs[vector_index];
	}
}

void c_shader_submission_interface::signal_light_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_light_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_light_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_light_switch_externs[vector_index];
	}
}

void c_shader_submission_interface::signal_object_lighting_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_object_lighting_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_object_lighting_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_object_lighting_switch_externs[vector_index];
	}
}

void c_shader_submission_interface::signal_view_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_view_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_view_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_view_switch_externs[vector_index];
	}
}

void c_shader_submission_interface::signal_extern_shader_has_changed(long extern_shader_index)
{
	m_extern_shader_index = extern_shader_index;
}

void c_shader_submission_interface::dirty_shader_externs()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_shader_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_shader_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_shader_switch_externs[vector_index];
	}
}

void c_shader_submission_interface::update_dirty_externs()
{
	unsigned long dirty_active_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long dirty_active_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long dirty_active_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	s_shader_pass_postprocess_extern const *shader_extern;

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		dirty_active_value_externs[vector_index] = m_dirty_value_externs[vector_index] & m_active_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		dirty_active_color_externs[vector_index] = m_dirty_color_externs[vector_index] & m_active_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		dirty_active_switch_externs[vector_index] = m_dirty_switch_externs[vector_index] & m_active_switch_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_value_externs[vector_index];

		while (dirty_flags)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_value_externs[extern_index] = rasterizer_get_shader_value_extern(extern_index);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_value_externs, extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_color_externs[vector_index];

		while (dirty_flags)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			rasterizer_get_shader_color_extern(extern_index, &m_color_externs[extern_index]);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_color_externs, extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_switch_externs[vector_index];

		while (dirty_flags)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_switch_externs[extern_index] = rasterizer_get_shader_switch_extern(extern_index, m_shader_level_of_detail->available_layer_flags);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_switch_externs, extern_index, false);
			BIT_VECTOR_SET_FLAG(m_changed_switch_externs, extern_index, true);
		}
	}

	shader_extern = (s_shader_pass_postprocess_extern const *)m_shader_pass_implementation->value_externs.address;
	for (long extern_index = 0; extern_index < m_shader_pass_implementation->value_externs.count; extern_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(m_active_value_externs, shader_extern->extern_index))
		{
			m_value_parameters[shader_extern->parameter_index] = m_value_externs[shader_extern->extern_index];
			SET_FLAG(m_dirty_value_parameters, shader_extern->parameter_index, true);
		}

		shader_extern++;
	}

	shader_extern = (s_shader_pass_postprocess_extern const *)m_shader_pass_implementation->color_externs.address;
	for (long extern_index = 0; extern_index < m_shader_pass_implementation->color_externs.count; extern_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(m_active_color_externs, shader_extern->extern_index))
		{
			m_color_parameters[shader_extern->parameter_index] = m_color_externs[shader_extern->extern_index];
			SET_FLAG(m_dirty_color_parameters, shader_extern->parameter_index, true);
		}

		shader_extern++;
	}

	shader_extern = (s_shader_pass_postprocess_extern const *)m_shader_pass_implementation->switch_externs.address;
	for (long extern_index = 0; extern_index < m_shader_pass_implementation->switch_externs.count; extern_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(m_active_switch_externs, shader_extern->extern_index))
		{
			m_switch_parameters[shader_extern->parameter_index] = m_switch_externs[shader_extern->extern_index];
			SET_FLAG(m_dirty_switch_parameters, shader_extern->parameter_index, true);
		}

		shader_extern++;
	}
}

void c_shader_submission_interface::submit_pixel_shader()
{
	D3DDevice::SetPixelShaderProgram(&m_pixel_shader);
	m_pixel_shader_is_new = false;
}

void c_shader_submission_interface::submit_dirty_bitmaps()
{
	unsigned long dirty_textures = m_dirty_textures;

	match_assert(THIS_FILE, 1286, m_shader_pass_implementation!=NULL);

	while (dirty_textures)
	{
		long texture_index = least_significant_bit(dirty_textures);

		if (m_textures[texture_index].bitmap_group_index != NONE)
		{
			long bitmap_index = 0;
			real mipmap_lod = 0.0f;

			if (!realcmp(m_textures[texture_index].bitmap_index, 0.0f))
			{
				bitmap_group const *bitmap = bitmap_group_get(m_textures[texture_index].bitmap_group_index);

				bitmap_index = real_to_long_floor(fmodf(m_textures[texture_index].bitmap_index, (real)bitmap->bitmaps.count));
			}

			if (!TEST_FLAG(m_textures[texture_index].flags, _shader_bitmap_state_highest_detail_bit))
			{
				mipmap_lod = calculate_desired_mipmap_lod(m_textures[texture_index].log_bitmap_dimension);
			}

			mipmap_lod = PIN(mipmap_lod, k_minimum_mipmap_lod, k_maximum_mipmap_lod);
			if (m_textures[texture_index].mipmap_lod > mipmap_lod)
			{
				rasterizer_set_texture_direct((short)texture_index, m_textures[texture_index].bitmap_group_index, (short)bitmap_index, mipmap_lod);
				m_textures[texture_index].mipmap_lod = mipmap_lod;
			}
		}

		SET_FLAG(dirty_textures, texture_index, false);
	}
}

void c_shader_submission_interface::update_shader_parameters()
{
	match_assert(THIS_FILE, 1326, m_shader_level_of_detail!=NULL);
	match_assert(THIS_FILE, 1327, m_shader_implementation!=NULL);

	s_shader_postprocess_bitmap const *bitmap = (s_shader_postprocess_bitmap const *)m_shader_level_of_detail->bitmaps.address + m_shader_implementation->bitmaps.start_index;
	s_shader_postprocess_bitmap_transform const *transform = (s_shader_postprocess_bitmap_transform const *)m_shader_level_of_detail->bitmap_transforms.address + m_shader_implementation->bitmap_transforms.start_index;
	s_shader_postprocess_value const *value = (s_shader_postprocess_value const *)m_shader_level_of_detail->values.address + m_shader_implementation->values.start_index;
	s_shader_postprocess_color const *color = (s_shader_postprocess_color const *)m_shader_level_of_detail->colors.address + m_shader_implementation->colors.start_index;

	for (long transform_index = 0; transform_index < m_shader_implementation->bitmap_transforms.count; transform_index++)
	{
		m_bitmap_parameters[transform->parameter_index].transform[transform->transform_index] = transform->value;
		SET_FLAG(m_dirty_bitmap_parameters, transform->parameter_index, true);
		transform++;
	}

	for (long bitmap_index = 0; bitmap_index < m_shader_implementation->bitmaps.count; bitmap_index++)
	{
		m_bitmap_parameters[bitmap->parameter_index].bitmap_group_index = bitmap->bitmap_group_index;
		m_bitmap_parameters[bitmap->parameter_index].flags = bitmap->flags;
		m_bitmap_parameters[bitmap->parameter_index].width = 1;
		m_bitmap_parameters[bitmap->parameter_index].height = 1;
		m_bitmap_parameters[bitmap->parameter_index].log_bitmap_dimension = bitmap->log_bitmap_dimension;
		bitmap++;
	}

	for (long value_index = 0; value_index < m_shader_implementation->values.count; value_index++)
	{
		m_value_parameters[value->parameter_index] = value->value;
		SET_FLAG(m_dirty_value_parameters, value->parameter_index, true);
		value++;
	}

	for (long color_index = 0; color_index < m_shader_implementation->colors.count; color_index++)
	{
		m_color_parameters[color->parameter_index] = color->color;
		SET_FLAG(m_dirty_color_parameters, color->parameter_index, true);
		color++;
	}
}

void c_shader_submission_interface::update_shader_overlays()
{
	match_assert(THIS_FILE, 1373, m_shader_level_of_detail!=NULL);
	match_assert(THIS_FILE, 1374, m_shader_implementation!=NULL);

	s_shader_postprocess_bitmap_transform_overlay const *shader_transform_overlay = (s_shader_postprocess_bitmap_transform_overlay const *)m_shader_level_of_detail->bitmap_transform_overlays.address + m_shader_implementation->bitmap_transform_overlays.start_index;
	s_shader_postprocess_value_overlay const *shader_value_overlay = (s_shader_postprocess_value_overlay const *)m_shader_level_of_detail->value_overlays.address + m_shader_implementation->value_overlays.start_index;
	s_shader_postprocess_color_overlay const *shader_color_overlay = (s_shader_postprocess_color_overlay const *)m_shader_level_of_detail->color_overlays.address + m_shader_implementation->color_overlays.start_index;

	for (long overlay_index = 0; overlay_index < m_shader_implementation->bitmap_transform_overlays.count; overlay_index++)
	{
		real value = evaluate_base_overlay(
			&shader_transform_overlay->function,
			shader_transform_overlay->input_name,
			shader_transform_overlay->range_name,
			shader_transform_overlay->time_period);

		m_bitmap_parameters[shader_transform_overlay->parameter_index].transform[shader_transform_overlay->transform_index] = shader_transform_overlay->function.map_to_output_range(value);
		SET_FLAG(m_dirty_bitmap_parameters, shader_transform_overlay->parameter_index, true);

		/* another bitmap has to be set again, whatever its level of detail */
		if (shader_transform_overlay->transform_index == 0)
		{
			m_bitmap_parameters[shader_transform_overlay->parameter_index].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
		}

		shader_transform_overlay++;
	}

	for (long overlay_index = 0; overlay_index < m_shader_implementation->value_overlays.count; overlay_index++)
	{
		real value = evaluate_base_overlay(
			&shader_value_overlay->function,
			shader_value_overlay->input_name,
			shader_value_overlay->range_name,
			shader_value_overlay->time_period);

		m_value_parameters[shader_value_overlay->parameter_index] = shader_value_overlay->function.map_to_output_range(value);
		SET_FLAG(m_dirty_value_parameters, shader_value_overlay->parameter_index, true);
		shader_value_overlay++;
	}

	for (long overlay_index = 0; overlay_index < m_shader_implementation->color_overlays.count; overlay_index++)
	{
		real value = evaluate_base_overlay(
			&shader_color_overlay->function,
			shader_color_overlay->input_name,
			shader_color_overlay->range_name,
			shader_color_overlay->time_period);

		shader_color_overlay->function.evaluate_color(value, &m_color_parameters[shader_color_overlay->parameter_index]);
		SET_FLAG(m_dirty_color_parameters, shader_color_overlay->parameter_index, true);
		shader_color_overlay++;
	}
}

real c_shader_submission_interface::evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period)
{
	real input = 0.0f;
	real range = 0.0f;

	if (global_rasterizer_state.extern_info && global_rasterizer_state.extern_info->context_interface)
	{
		input = global_rasterizer_state.extern_info->context_interface(global_rasterizer_state.extern_info->context, input_name);
		range = global_rasterizer_state.extern_info->context_interface(global_rasterizer_state.extern_info->context, range_name);
	}

	match_assert(THIS_FILE, 1428, function!=NULL);

	if (input_name == _string_id_empty_string)
	{
		input = global_frame_parameters.time / time_period;
		if (function->get_function_type() != c_function_definition::_function_type_periodic)
		{
			input = fmodf(input, 1.0f);
		}
	}

	return function->evaluate(input, range);
}

bool c_shader_submission_interface::build_constant(real_vector4d *constant, long parameter_index, long component_mask, long value_function, long texture_stage_index, bool force)
{
	bool result = false;

	if (component_mask < _shader_component_mask_x_uniform_scale)
	{
		if (component_mask != _shader_component_mask_xyz_rgb_color)
		{
			if (TEST_FLAG(m_dirty_value_parameters, parameter_index) || force)
			{
				real value = m_value_parameters[parameter_index];

				switch (value_function)
				{
				case _shader_value_function_one_minus:
					value = 1.0f - value;
					break;
				case _shader_value_function_cosine:
					value = PIN(0.5f * cosine(value * k_2pi) + 0.5f, 0.0f, 1.0f);
					break;
				case _shader_value_function_one_minus_cosine:
					value = PIN(0.5f - 0.5f * cosine(value * k_2pi), 0.0f, 1.0f);
					break;
				case _shader_value_function_sine:
					value = PIN(0.5f * sine(value * k_2pi) + 0.5f, 0.0f, 1.0f);
					break;
				case _shader_value_function_one_minus_sine:
					value = PIN(0.5f - 0.5f * sine(value * k_2pi), 0.0f, 1.0f);
					break;
				}

				constant->n[component_mask] = value;
				result = true;
			}
		}
		else
		{
			if (TEST_FLAG(m_dirty_color_parameters, parameter_index) || force)
			{
				constant->i = m_color_parameters[parameter_index].red;
				constant->j = m_color_parameters[parameter_index].green;
				constant->k = m_color_parameters[parameter_index].blue;
				result = true;
			}
		}
	}
	else
	{
		if (TEST_FLAG(m_dirty_bitmap_parameters, parameter_index) || force)
		{
			s_shader_bitmap_state const *transform = &m_bitmap_parameters[parameter_index];
			real_matrix4x3 matrix;
			real sin_theta = 0.0f;
			real cos_theta = 1.0f;
			real scale_x = transform->scale.i;
			real scale_y = transform->scale.j;

			result = true;

			csmemset(&matrix, 0, sizeof(matrix));

			if (!realcmp(transform->rotation, 0.0f))
			{
				sin_theta = sine(transform->rotation * k_2pi);
				cos_theta = cosine(transform->rotation * k_2pi);
			}

			if (texture_stage_index != NONE)
			{
				scale_x = m_textures[texture_stage_index].width * scale_x;
				scale_y = m_textures[texture_stage_index].height * scale_y;
			}

			matrix.forward.i = scale_x * cos_theta;
			matrix.left.i = -scale_x * sin_theta;
			matrix.position.x = (1.0f - cos_theta + sin_theta) * scale_x * 0.5f + transform->translation.i;
			matrix.forward.j = scale_y * sin_theta;
			matrix.left.j = scale_y * cos_theta;
			matrix.position.y = (1.0f - cos_theta - sin_theta) * scale_y * 0.5f + transform->translation.j;
			matrix.up.k = transform->scale.k;
			matrix.position.z = transform->translation.k;

			switch (component_mask)
			{
			case _shader_component_mask_x_uniform_scale:
			case _shader_component_mask_y_uniform_scale:
			case _shader_component_mask_z_uniform_scale:
			case _shader_component_mask_w_uniform_scale:
				constant->n[component_mask - _shader_component_mask_x_uniform_scale] = matrix.forward.i;
				break;
			case _shader_component_mask_xy_2d_scale:
				constant->i = matrix.forward.i;
				constant->j = matrix.left.j;
				break;
			case _shader_component_mask_zw_2d_scale:
				constant->k = matrix.forward.i;
				constant->l = matrix.left.j;
				break;
			case _shader_component_mask_xy_2d_translation:
				constant->i = matrix.position.x;
				constant->j = matrix.position.y;
				break;
			case _shader_component_mask_zw_2d_translation:
				constant->k = matrix.position.x;
				constant->l = matrix.position.y;
				break;
			case _shader_component_mask_xyzw_2d_simple_transform:
				constant->i = matrix.forward.i;
				constant->j = matrix.left.j;
				constant->k = matrix.position.x;
				constant->l = matrix.position.y;
				break;
			case _shader_component_mask_xyw_row1_2d_affine_transform:
				constant->i = matrix.forward.i;
				constant->j = matrix.left.i;
				constant->k = 0.0f;
				constant->l = matrix.position.x;
				break;
			case _shader_component_mask_xyw_row2_2d_affine_transform:
				constant->i = matrix.forward.j;
				constant->j = matrix.left.j;
				constant->k = 0.0f;
				constant->l = matrix.position.y;
				break;
			case _shader_component_mask_xyz_3d_scale:
				constant->i = matrix.forward.i;
				constant->j = matrix.left.j;
				constant->k = matrix.up.k;
				break;
			case _shader_component_mask_xyz_3d_translation:
				constant->i = matrix.position.x;
				constant->j = matrix.position.y;
				constant->k = matrix.position.z;
				break;
			case _shader_component_mask_xyzw_row1_3d_affine_transform:
				constant->i = matrix.forward.i;
				constant->j = matrix.left.i;
				constant->k = matrix.up.i;
				constant->l = matrix.position.x;
				break;
			case _shader_component_mask_xyzw_row2_3d_affine_transform:
				constant->i = matrix.forward.j;
				constant->j = matrix.left.j;
				constant->k = matrix.up.j;
				constant->l = matrix.position.y;
				break;
			case _shader_component_mask_xyzw_row3_3d_affine_transform:
				constant->i = matrix.forward.k;
				constant->j = matrix.left.k;
				constant->k = matrix.up.k;
				constant->l = matrix.position.z;
				break;
			default:
				match_unreachable(THIS_FILE, 1608);
				break;
			}
		}
	}

	return result;
}

static inline bool pixel_shader_parameters_dirty(unsigned long parameter_flags, unsigned long dirty_parameters)
{
	return TEST_MASK(parameter_flags, dirty_parameters);
}

void c_shader_submission_interface::build_pixel_shader_constants()
{
	real_vector4d constant = { 0.0f, 0.0f, 0.0f, 0.0f };
	pixel32 pixel32_constant = 0;
	unsigned long color_mask = 0;
	unsigned long dirty_constant0 = 0;
	unsigned long dirty_constant1 = 0;
	bool final_constant0_dirty = false;
	bool final_constant1_dirty = false;

	match_assert(THIS_FILE, 1629, m_shader_pass_implementation!=NULL);

	if (m_shader_pass_implementation->pixel_shader_fragments.count == 0)
	{
		if (pixel_shader_parameters_dirty(m_shader_pass_implementation->value_parameter_flags, m_dirty_value_parameters)
			|| pixel_shader_parameters_dirty(m_shader_pass_implementation->color_parameter_flags, m_dirty_color_parameters)
			|| m_pixel_shader_is_new)
		{
			s_shader_pass_postprocess_pixel_shader_constant const *current_constant = (s_shader_pass_postprocess_pixel_shader_constant const *)m_shader_pass_implementation->pixel_shader_constants.address;

			for (long constant_index = 0; constant_index < m_shader_pass_implementation->pixel_shader_constants.count; constant_index++)
			{
				if (build_constant(&constant, current_constant->parameter_index, current_constant->component_mask, current_constant->value_function, NONE, m_pixel_shader_is_new))
				{
					if (current_constant->component_mask == _shader_component_mask_xyz_rgb_color && TEST_FLAG(current_constant->flags, _shader_pixel_constant_bias_bit))
					{
						constant.i = constant.i * 0.5f + 0.5f;
						constant.j = constant.j * 0.5f + 0.5f;
						constant.k = constant.k * 0.5f + 0.5f;
					}

					constant.i = PIN(constant.i, 0.0f, 1.0f);
					constant.j = PIN(constant.j, 0.0f, 1.0f);
					constant.k = PIN(constant.k, 0.0f, 1.0f);
					constant.l = PIN(constant.l, 0.0f, 1.0f);
					pixel32_constant = real_a_rgb_color_to_pixel32(constant.l, (real_rgb_color const *)&constant);
					color_mask = component_masks[current_constant->component_mask];

					if (current_constant->combiner_index != k_final_combiner_index)
					{
						if (current_constant->register_index == 0)
						{
							m_pixel_shader.PSConstant0[current_constant->combiner_index] = (m_pixel_shader.PSConstant0[current_constant->combiner_index] & ~color_mask) | (pixel32_constant & color_mask);
							SET_FLAG(dirty_constant0, current_constant->combiner_index, true);
						}
						else
						{
							m_pixel_shader.PSConstant1[current_constant->combiner_index] = (m_pixel_shader.PSConstant1[current_constant->combiner_index] & ~color_mask) | (pixel32_constant & color_mask);
							SET_FLAG(dirty_constant1, current_constant->combiner_index, true);
						}
					}
					else
					{
						if (current_constant->register_index == 0)
						{
							m_pixel_shader.PSFinalCombinerConstant0 = (m_pixel_shader.PSFinalCombinerConstant0 & ~color_mask) | (pixel32_constant & color_mask);
							final_constant0_dirty = true;
						}
						else
						{
							m_pixel_shader.PSFinalCombinerConstant1 = (m_pixel_shader.PSFinalCombinerConstant1 & ~color_mask) | (pixel32_constant & color_mask);
							final_constant1_dirty = true;
						}
					}
				}

				current_constant++;
			}
		}
	}
	else
	{
		long first_combiner_index = 0;
		s_shader_pass_postprocess_pixel_shader_permutation const *permutations = (s_shader_pass_postprocess_pixel_shader_permutation const *)m_shader_pass_implementation->pixel_shader_permutations.address;
		s_shader_pass_postprocess_pixel_shader_constant const *constants = (s_shader_pass_postprocess_pixel_shader_constant const *)m_shader_pass_implementation->pixel_shader_constants.address;

		for (long fragment_index = 0; fragment_index < m_shader_pass_implementation->pixel_shader_fragments.count; fragment_index++)
		{
			s_shader_pass_postprocess_pixel_shader_fragment const *fragment = TAG_BLOCK_GET_ELEMENT(&m_shader_pass_implementation->pixel_shader_fragments, fragment_index, s_shader_pass_postprocess_pixel_shader_fragment);
			s_shader_pass_postprocess_pixel_shader_permutation const *current_permutation = NULL;
			s_shader_pass_postprocess_pixel_shader_constant const *current_constant = NULL;

			if (fragment->switch_parameter_index == NONE)
			{
				current_permutation = permutations + fragment->permutations.start_index;
			}
			else
			{
				match_assert(THIS_FILE, 1705, m_switch_parameters[fragment->switch_parameter_index]<fragment->permutations.count);
				current_permutation = permutations + fragment->permutations.start_index + m_switch_parameters[fragment->switch_parameter_index];
				match_assert(THIS_FILE, 1708, current_permutation->enum_index==m_switch_parameters[fragment->switch_parameter_index]);
			}

			if (pixel_shader_parameters_dirty(current_permutation->value_parameter_flags, m_dirty_value_parameters)
				|| pixel_shader_parameters_dirty(current_permutation->color_parameter_flags, m_dirty_color_parameters)
				|| m_pixel_shader_is_new)
			{
				current_constant = constants + current_permutation->constants.start_index;
				for (long constant_index = 0; constant_index < current_permutation->constants.count; constant_index++)
				{
					if (build_constant(&constant, current_constant->parameter_index, current_constant->component_mask, current_constant->value_function, NONE, m_pixel_shader_is_new))
					{
						if (current_constant->component_mask == _shader_component_mask_xyz_rgb_color && TEST_FLAG(current_constant->flags, _shader_pixel_constant_bias_bit))
						{
							constant.i = constant.i * 0.5f + 0.5f;
							constant.j = constant.j * 0.5f + 0.5f;
							constant.k = constant.k * 0.5f + 0.5f;
						}

						constant.i = PIN(constant.i, 0.0f, 1.0f);
						constant.j = PIN(constant.j, 0.0f, 1.0f);
						constant.k = PIN(constant.k, 0.0f, 1.0f);
						constant.l = PIN(constant.l, 0.0f, 1.0f);
						pixel32_constant = real_a_rgb_color_to_pixel32(constant.l, (real_rgb_color const *)&constant);
						color_mask = component_masks[current_constant->component_mask];

						if (current_constant->combiner_index != k_final_combiner_index)
						{
							if (current_constant->register_index == 0)
							{
								m_pixel_shader.PSConstant0[current_constant->combiner_index + first_combiner_index] = (m_pixel_shader.PSConstant0[current_constant->combiner_index + first_combiner_index] & ~color_mask) | (pixel32_constant & color_mask);
								SET_FLAG(dirty_constant0, current_constant->combiner_index + first_combiner_index, true);
							}
							else
							{
								m_pixel_shader.PSConstant1[current_constant->combiner_index + first_combiner_index] = (m_pixel_shader.PSConstant1[current_constant->combiner_index + first_combiner_index] & ~color_mask) | (pixel32_constant & color_mask);
								SET_FLAG(dirty_constant1, current_constant->combiner_index + first_combiner_index, true);
							}
						}
						else
						{
							if (current_constant->register_index == 0)
							{
								m_pixel_shader.PSFinalCombinerConstant0 = (m_pixel_shader.PSFinalCombinerConstant0 & ~color_mask) | (pixel32_constant & color_mask);
								final_constant0_dirty = true;
							}
							else
							{
								m_pixel_shader.PSFinalCombinerConstant1 = (m_pixel_shader.PSFinalCombinerConstant1 & ~color_mask) | (pixel32_constant & color_mask);
								final_constant1_dirty = true;
							}
						}
					}

					current_constant++;
				}
			}

			first_combiner_index += current_permutation->combiners.count;
		}
	}

	if (!m_pixel_shader_is_new)
	{
		while (dirty_constant0)
		{
			long combiner_index = least_significant_bit(dirty_constant0);

			SET_FLAG(dirty_constant0, combiner_index, false);
			D3DDevice::SetRenderState((D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT0_0 + combiner_index), m_pixel_shader.PSConstant0[combiner_index]);
		}

		while (dirty_constant1)
		{
			long combiner_index = least_significant_bit(dirty_constant1);

			SET_FLAG(dirty_constant1, combiner_index, false);
			D3DDevice::SetRenderState((D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT1_0 + combiner_index), m_pixel_shader.PSConstant1[combiner_index]);
		}

		if (final_constant0_dirty)
		{
			D3DDevice::SetRenderState(D3DRS_PSFINALCOMBINERCONSTANT0, m_pixel_shader.PSFinalCombinerConstant0);
		}

		if (final_constant1_dirty)
		{
			D3DDevice::SetRenderState(D3DRS_PSFINALCOMBINERCONSTANT1, m_pixel_shader.PSFinalCombinerConstant1);
		}
	}
}

void c_shader_submission_interface::build_pixel_shader()
{
	match_assert(THIS_FILE, 1803, m_shader_pass_implementation!=NULL);

	unsigned long combiner_count = 0;
	s_shader_pass_postprocess_pixel_shader_permutation const *permutations = (s_shader_pass_postprocess_pixel_shader_permutation const *)m_shader_pass_implementation->pixel_shader_permutations.address;
	s_pixel_shader_combiner const *combiners = (s_pixel_shader_combiner const *)m_shader_pass_implementation->pixel_shader_combiners.address;
	bool has_final_combiner = false;

	m_pixel_shader.PSTextureModes = m_shader_pass_implementation->pixel_shader.PSTextureModes;
	m_pixel_shader.PSInputTexture = m_shader_pass_implementation->pixel_shader.PSInputTexture;
	m_pixel_shader.PSDotMapping = m_shader_pass_implementation->pixel_shader.PSDotMapping;

	for (long fragment_index = 0; fragment_index < m_shader_pass_implementation->pixel_shader_fragments.count; fragment_index++)
	{
		s_shader_pass_postprocess_pixel_shader_fragment const *fragment = TAG_BLOCK_GET_ELEMENT(&m_shader_pass_implementation->pixel_shader_fragments, fragment_index, s_shader_pass_postprocess_pixel_shader_fragment);
		s_shader_pass_postprocess_pixel_shader_permutation const *current_permutation = NULL;
		s_pixel_shader_combiner const *combiner = NULL;

		if (fragment->switch_parameter_index == NONE)
		{
			current_permutation = permutations + fragment->permutations.start_index;
		}
		else
		{
			match_assert(THIS_FILE, 1827, m_switch_parameters[fragment->switch_parameter_index]<fragment->permutations.count);
			current_permutation = permutations + fragment->permutations.start_index + m_switch_parameters[fragment->switch_parameter_index];
			match_assert(THIS_FILE, 1830, current_permutation->enum_index==m_switch_parameters[fragment->switch_parameter_index]);
		}

		combiner = combiners + current_permutation->combiners.start_index;

		for (long combiner_index = 0; combiner_index < current_permutation->combiners.count; combiner_index++)
		{
			if (!(current_permutation->flags & FLAG(_pixel_shader_permutation_has_final_combiner_bit)) || combiner_index + 1 != current_permutation->combiners.count)
			{
				m_pixel_shader.PSRGBInputs[combiner_count] = combiner->rgb_inputs;
				m_pixel_shader.PSRGBOutputs[combiner_count] = combiner->rgb_outputs;
				m_pixel_shader.PSAlphaInputs[combiner_count] = combiner->alpha_inputs;
				m_pixel_shader.PSAlphaOutputs[combiner_count] = combiner->alpha_outputs;
				m_pixel_shader.PSConstant0[combiner_count] = combiner->constant0;
				m_pixel_shader.PSConstant1[combiner_count] = combiner->constant1;
				combiner_count++;
			}
			else
			{
				m_pixel_shader.PSFinalCombinerInputsABCD = combiner->rgb_inputs;
				m_pixel_shader.PSFinalCombinerInputsEFG = combiner->alpha_inputs;
				m_pixel_shader.PSFinalCombinerConstant0 = combiner->constant0;
				m_pixel_shader.PSFinalCombinerConstant1 = combiner->constant1;
				has_final_combiner = true;
				break;
			}

			combiner++;
		}
	}

	if (!has_final_combiner)
	{
		m_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		m_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	}

	m_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(FLOOR(combiner_count, 1), PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	m_pixel_shader_is_new = true;
}

real c_shader_submission_interface::calculate_desired_mipmap_lod(real log_bitmap_dimension)
{
	real mipmap_lod = 0.0f;

	if (!render.force_highest_level_of_detail)
	{
		mipmap_lod = log_bitmap_dimension + m_log_mipmap_scale - k_mipmap_lod_bias;
		mipmap_lod = PIN(mipmap_lod, 0.0f, k_maximum_desired_mipmap_lod);
	}

	return mipmap_lod;
}

static long shader_level_of_detail_get_pass_old(s_shader_postprocess_level_of_detail const *shader_level_of_detail, long layer_index, long pass_index)
{
	match_assert(THIS_FILE, 1901, shader_level_of_detail!=NULL);

	s_tag_block_index const *layer = TAG_BLOCK_GET_ELEMENT(&shader_level_of_detail->layers, layer_index, s_tag_block_index);
	s_shader_postprocess_pass const *pass = TAG_BLOCK_GET_ELEMENT(&shader_level_of_detail->passes, layer->start_index + pass_index, s_shader_postprocess_pass);

	return pass->pass.index;
}

static s_shader_postprocess_implementation const *shader_level_of_detail_get_implementation_old(s_shader_postprocess_level_of_detail const *shader_level_of_detail, long layer_index, long pass_index, long implementation_index)
{
	match_assert(THIS_FILE, 1914, shader_level_of_detail!=NULL);

	s_tag_block_index const *layer = TAG_BLOCK_GET_ELEMENT(&shader_level_of_detail->layers, layer_index, s_tag_block_index);
	s_shader_postprocess_pass const *pass = TAG_BLOCK_GET_ELEMENT(&shader_level_of_detail->passes, layer->start_index + pass_index, s_shader_postprocess_pass);

	return TAG_BLOCK_GET_ELEMENT(&shader_level_of_detail->implementations, pass->implementations.start_index + implementation_index, s_shader_postprocess_implementation);
}

#ifdef OPENH2_NATIVE
/* port: the pass stores the pixel shader on a two-byte boundary. */
static void copy_pixel_shader(D3DPIXELSHADERDEF *shader, s_shader_pass_postprocess_implementation_new const *implementation)
{
	static_assert(sizeof(*shader) <= sizeof(implementation->pixel_shader));
	csmemcpy(shader, implementation->pixel_shader, sizeof(*shader));
}
#endif

void c_shader_submission_interface_new::submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels)
{
	s_shader_pass_postprocess_definition_new const *pass_definition = shader_get_pass_postprocess_definition(shader_index, level_of_detail, layer_index, pass_index);
	s_shader_pass_postprocess_implementation_new const *pass_implementation = pass_definition->get_implementation(implementation_index);
	bool implementation_changed = pass_implementation != m_shader_pass_implementation || pass_definition != m_shader_pass_definition;
	bool shader_changed = shader_index != m_shader_index;

	m_previous_shader_index = m_shader_index;
	m_shader_index = shader_index;

	implementation_changed = implementation_changed || rasterizer_debug_options.shader_submit_unified_super_safe;
	shader_changed = shader_changed || rasterizer_debug_options.shader_submit_unified_safe;

	if (rasterizer_debug_options.shader_submit_force_extern_refresh)
	{
		csmemset(m_dirty_value_externs, NONE, sizeof(m_dirty_value_externs));
		csmemset(m_dirty_color_externs, NONE, sizeof(m_dirty_color_externs));
		csmemset(m_dirty_switch_externs, NONE, sizeof(m_dirty_switch_externs));
	}

	if (shader_submit_record_globals_active || shader_submit_record_globals_active_verbose)
	{
		shader_submit_record_globals_active = true;
		record_shader_submit_info(shader_index, layer_index, level_of_detail, shader_changed, implementation_changed);
	}

	if (shader_changed)
	{
		rasterizer_profile_increment_shader_changes();
	}

	m_mipmap_scale = lod_screen_pixels > 0.0f ? 1.0f / lod_screen_pixels : 100000.0f;
	m_log_mipmap_scale = log(m_mipmap_scale) * k_natural_log_2;
	csmemset(m_changed_switch_externs, 0, sizeof(m_changed_switch_externs));
	m_pixel_shader_is_new = false;
	m_dirty_pixel_constants[0] = 0;
	m_dirty_pixel_constants[1] = 0;

	if (implementation_changed || shader_changed)
	{
		m_shader_definition = shader_postprocess_definition_get(shader_index);

		s_shader_template const *shader_template = (s_shader_template const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, m_shader_definition->shader_template_index);

		m_template_definition = TAG_BLOCK_GET_ELEMENT(&shader_template->postprocess_definition, 0, s_shader_template_postprocess_definition_new);
		m_template_level_of_detail = m_template_definition->get_level_of_detail(level_of_detail);

		s_tag_block_index const *layer = m_template_definition->get_layer(m_template_level_of_detail->layers.start_index + layer_index);

		m_template_pass = m_template_definition->get_pass(layer->start_index + pass_index);
		m_template_implementation = m_template_definition->get_implementation(m_template_pass->implementations.start_index + implementation_index);

		dirty_shader_externs();
		submit_bitmaps(m_template_implementation->bitmaps);
		submit_vertex_constants(m_template_implementation->vertex_constants);
		rasterizer_profile_insert_marker("shader changed", global_real_argb_red);
	}

	if (implementation_changed)
	{
		if (m_shader_pass_implementation && m_shader_pass_definition)
		{
			submit_render_states(m_shader_pass_implementation->default_render_states);
		}

		m_shader_pass_definition = pass_definition;
		m_shader_pass_implementation = pass_implementation;
		csmemcpy(m_active_value_externs, m_shader_pass_implementation->required_value_externs, sizeof(m_active_value_externs));
		csmemcpy(m_active_color_externs, m_shader_pass_implementation->required_color_externs, sizeof(m_active_color_externs));
		csmemcpy(m_active_switch_externs, m_shader_pass_implementation->required_switch_externs, sizeof(m_active_switch_externs));
		submit_render_states(m_shader_pass_implementation->render_states);
		submit_texture_states(m_shader_pass_implementation->texture_states);
		rasterizer_profile_insert_marker("implementation changed", global_real_argb_red);
	}

	update_dirty_externs();

	if (implementation_changed || (m_changed_switch_externs[0] & m_active_switch_externs[0]))
	{
		m_pixel_shader_is_new = true;

		if (m_shader_pass_implementation->ps_fragments.count == 0)
		{
#ifdef OPENH2_NATIVE
			/* port: copy the complete shader from the packed pass. */
			copy_pixel_shader(&m_pixel_shader, m_shader_pass_implementation);
#else
			m_pixel_shader = *(D3DPIXELSHADERDEF const *)&m_shader_pass_implementation->pixel_shader;
#endif
		}
		else
		{
			build_pixel_shader();
		}
	}

	if (implementation_changed || shader_changed || (m_changed_switch_externs[0] & m_active_switch_externs[0]))
	{
		submit_pixel_constants(m_template_implementation->pixel_constants);
	}

	submit_shader_volatile_bitmap_state(level_of_detail, layer_index, pass_index, implementation_index);
	submit_textures(m_shader_pass_implementation->textures);
	submit_pass_vertex_constants(m_shader_pass_implementation->vertex_constant_externs);
	submit_pass_pixel_constants(m_shader_pass_implementation->pixel_constant_externs);
	submit_pass_render_states(m_shader_pass_implementation->render_state_externs);
	submit_pass_texture_states(m_shader_pass_implementation->texture_state_externs);
	submit_shader_volatile_state(level_of_detail, layer_index, pass_index, implementation_index);
	submit_dirty_vn_constants();
	submit_dirty_cn_constants();
	submit_dirty_bitmaps();
	rasterizer_synchronize_textures();

	if (m_pixel_shader_is_new)
	{
		submit_pixel_shader();
	}
	else
	{
		submit_dirty_pixel_shader_constants();
	}

	if (global_rasterizer_state.light.valid && debug_light_passes)
	{
		char string[256];

		csnzprintf(string, sizeof(string), "(%d) %s", implementation_index, tag_name_strip_path(tag_get_name(shader_get_pass_definition_index(shader_index, level_of_detail, layer_index, pass_index))));
		rasterizer_debug_string_append(string);
	}

	if (rasterizer_screenshot_in_progress())
	{
		real mipmap_lod_bias = rasterizer_screenshot_mipmap_lod_bias();

		for (long stage = 0; stage < D3DTSS_MAXSTAGES; stage++)
		{
			real stage_mipmap_lod_bias;

			D3DDevice::GetTextureStageState(stage, D3DTSS_MIPMAPLODBIAS, (DWORD *)&stage_mipmap_lod_bias);

			if (stage_mipmap_lod_bias >= 0.0f)
			{
				stage_mipmap_lod_bias = stage_mipmap_lod_bias + mipmap_lod_bias;
				D3DDevice::SetTextureStageState(stage, D3DTSS_MIPMAPLODBIAS, *(DWORD *)&stage_mipmap_lod_bias);
			}
		}
	}
}

void c_shader_submission_interface_new::submit_bitmaps(s_tag_block_index const &bitmaps)
{
#ifdef OPENH2_NATIVE
	/* port: check the template remappings against this shader and its bitmap slots. */
	if (!bitmaps.count)
		return;
	if (!cache_file_tag_block_valid<s_shader_template_postprocess_remapping_new>(m_template_definition->remappings) ||
		bitmaps.start_index + bitmaps.count > m_template_definition->remappings.count ||
		!cache_file_tag_block_valid<s_shader_postprocess_bitmap_new>(m_shader_definition->bitmaps))
		throw std::runtime_error("invalid shader bitmap table");
	for (long index = 0; index < bitmaps.count; index++)
	{
		s_shader_template_postprocess_remapping_new const *binding = m_template_definition->get_remapping(bitmaps.start_index + index);
		if (binding->bitmap.transform_index >= NUMBEROF(m_bitmaps) || binding->bitmap.source_index >= m_shader_definition->bitmaps.count)
			throw std::runtime_error("invalid shader bitmap mapping");
	}
#endif
	s_shader_postprocess_bitmap_new const *shader_bitmaps = m_shader_definition->get_bitmap(0);
	s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(bitmaps.start_index);

	for (long i = 0; i < bitmaps.count; i++)
	{
		s_shader_bitmap_state *bitmap_state = &m_bitmaps[remapping->bitmap.transform_index];

		if (shader_bitmaps[remapping->bitmap.source_index].bitmap_group_index != NONE)
		{
			s_shader_postprocess_bitmap_new const *bitmap = &shader_bitmaps[remapping->bitmap.source_index];

			bitmap_state->bitmap_group_index = bitmap->bitmap_group_index;
			bitmap_state->bitmap_index = (real)bitmap->bitmap_index;
			bitmap_state->log_bitmap_dimension = bitmap->log_bitmap_dimension;
		}
		else
		{
			bitmap_state->bitmap_group_index = global_rasterizer_data->default_textures[_bitmap_type_2d].index;
			bitmap_state->bitmap_index = 0.0f;
			bitmap_state->log_bitmap_dimension = 0.0f;
		}

		bitmap_state->mipmap_lod = k_maximum_mipmap_lod + 1.0f;
		remapping++;
	}
}

void c_shader_submission_interface_new::submit_vertex_constants(s_tag_block_index const &vertex_constants)
{
	real_vector4d *vertex_registers[2] = { m_vn_constants, m_cn_constants };
	unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };
	real_vector4d const *shader_constants = m_shader_definition->get_vertex_constant(0);
	s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(vertex_constants.start_index);

	for (long i = 0; i < vertex_constants.count; i++)
	{
		real_vector4d *destination = &vertex_registers[remapping->vertex_constant.register_bank][remapping->vertex_constant.constant_index];
		real_vector4d const *source = &shader_constants[remapping->vertex_constant.source_index];

		SET_FLAG(*dirty_constants[remapping->vertex_constant.register_bank], remapping->vertex_constant.constant_index, true);

		switch (remapping->vertex_constant.component_mask)
		{
		case _shader_component_mask_x_value:
		case _shader_component_mask_x_uniform_scale:
			destination->i = source->i;
			break;
		case _shader_component_mask_y_value:
		case _shader_component_mask_y_uniform_scale:
			destination->j = source->j;
			break;
		case _shader_component_mask_z_value:
		case _shader_component_mask_z_uniform_scale:
			destination->k = source->k;
			break;
		case _shader_component_mask_w_value:
		case _shader_component_mask_w_uniform_scale:
			destination->l = source->l;
			break;
		case _shader_component_mask_xyz_rgb_color:
		case _shader_component_mask_xyz_3d_scale:
		case _shader_component_mask_xyz_3d_translation:
			destination->i = source->i;
			destination->j = source->j;
			destination->k = source->k;
			break;
		case _shader_component_mask_xy_2d_scale:
		case _shader_component_mask_xy_2d_translation:
			destination->i = source->i;
			destination->j = source->j;
			break;
		case _shader_component_mask_zw_2d_scale:
		case _shader_component_mask_zw_2d_translation:
			destination->k = source->k;
			destination->l = source->l;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			*destination = *source;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			destination->i = source->i;
			destination->j = source->j;
			destination->l = source->l;
			break;
		}

		remapping++;
	}
}

#ifdef OPENH2_NATIVE
/* port: the final combiner has separate storage from the regular stages. */
static void check_pixel_constant_stage(long stage_index)
{
	if (stage_index < 0 || stage_index >= k_final_combiner_index)
		throw std::runtime_error("invalid pixel constant stage");
}
#endif

void c_shader_submission_interface_new::submit_pixel_constants(s_tag_block_index const &pixel_constants)
{
	unsigned long const *shader_constants = m_shader_definition->get_pixel_constant(0);
	s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(pixel_constants.start_index);

	if (m_shader_pass_implementation->ps_fragments.count == 0)
	{
		for (long i = 0; i < pixel_constants.count; i++)
		{
			unsigned long mask = component_masks[remapping->pixel_constant.component_mask];
			unsigned long constant = shader_constants[remapping->pixel_constant.source_index];

			if (remapping->pixel_constant.combiner_stage_index != k_final_combiner_index)
			{
#ifdef OPENH2_NATIVE
				/* port: use only regular pixel constant slots here. */
				check_pixel_constant_stage(remapping->pixel_constant.combiner_stage_index);
#endif
				if (remapping->pixel_constant.constant_index == 0)
				{
					SET_MASKED_BITS(m_pixel_shader.PSConstant0[remapping->pixel_constant.combiner_stage_index], mask, constant);
					SET_FLAG(m_dirty_pixel_constants[0], remapping->pixel_constant.combiner_stage_index, true);
				}
				else
				{
					SET_MASKED_BITS(m_pixel_shader.PSConstant1[remapping->pixel_constant.combiner_stage_index], mask, constant);
					SET_FLAG(m_dirty_pixel_constants[1], remapping->pixel_constant.combiner_stage_index, true);
				}
			}
			else
			{
				if (remapping->pixel_constant.constant_index == 0)
				{
					SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant0, mask, constant);
					SET_FLAG(m_dirty_pixel_constants[0], k_final_combiner_index, true);
				}
				else
				{
					SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant1, mask, constant);
					SET_FLAG(m_dirty_pixel_constants[1], k_final_combiner_index, true);
				}
			}

			remapping++;
		}
	}
	else
	{
		s_pixel_shader_fragment const *fragments = m_shader_pass_definition->get_ps_fragment(m_shader_pass_implementation->ps_fragments.start_index);

		for (long i = 0; i < pixel_constants.count; i++)
		{
#ifdef OPENH2_NATIVE
			/* port: fragment indices are local to this implementation. */
			if (remapping->pixel_constant.fragment_index >= m_shader_pass_implementation->ps_fragments.count)
				throw std::runtime_error("invalid pixel constant fragment");
#endif
			match_assert(THIS_FILE, 2384, remapping->pixel_constant.fragment_index>=0 && remapping->pixel_constant.fragment_index<m_shader_pass_implementation->ps_fragments.count);

			s_pixel_shader_fragment const *fragment = &fragments[remapping->pixel_constant.fragment_index];

			if (fragment->switch_parameter_index == NONE || remapping->pixel_constant.permutation_index == m_switch_externs[fragment->switch_parameter_index])
			{
				unsigned long mask = component_masks[remapping->pixel_constant.component_mask];
				unsigned long constant = shader_constants[remapping->pixel_constant.source_index];

				if (remapping->pixel_constant.combiner_stage_index != k_final_combiner_index)
				{
					long stage_index = remapping->pixel_constant.combiner_stage_index + m_fragment_first_stages[remapping->pixel_constant.fragment_index];
#ifdef OPENH2_NATIVE
					/* port: check the resolved stage for the active permutation. */
					check_pixel_constant_stage(stage_index);
#endif

					if (remapping->pixel_constant.constant_index == 0)
					{
						SET_MASKED_BITS(m_pixel_shader.PSConstant0[stage_index], mask, constant);
						SET_FLAG(m_dirty_pixel_constants[0], stage_index, true);
					}
					else
					{
						SET_MASKED_BITS(m_pixel_shader.PSConstant1[stage_index], mask, constant);
						SET_FLAG(m_dirty_pixel_constants[1], stage_index, true);
					}
				}
				else
				{
					if (remapping->pixel_constant.constant_index == 0)
					{
						SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant0, mask, constant);
						SET_FLAG(m_dirty_pixel_constants[0], k_final_combiner_index, true);
					}
					else
					{
						SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant1, mask, constant);
						SET_FLAG(m_dirty_pixel_constants[1], k_final_combiner_index, true);
					}
				}
			}

			remapping++;
		}
	}
}

void c_shader_submission_interface_new::submit_shader_volatile_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index)
{
	if (level_of_detail_index < m_shader_definition->levels_of_detail.count)
	{
		s_shader_postprocess_level_of_detail_new const *level_of_detail = m_shader_definition->get_level_of_detail(level_of_detail_index);

		if ((level_of_detail->available_layer_flags & FLAG(layer_index)) && layer_index < level_of_detail->layers.count)
		{
			s_tag_block_index const *layer = m_shader_definition->get_layer(level_of_detail->layers.start_index + layer_index);

			if (pass_index < layer->count)
			{
				s_tag_block_index const *pass = m_shader_definition->get_pass(layer->start_index + pass_index);

				if (implementation_index < pass->count)
				{
					s_shader_postprocess_implementation_new const *implementation = m_shader_definition->get_implementation(pass->start_index + implementation_index);

					submit_volatile_pixel_constants(implementation->pixel_constants);
					submit_volatile_vertex_constants(implementation->vertex_constants);
					submit_volatile_render_states(implementation->render_states);
					submit_volatile_texture_states(implementation->texture_states);
				}
			}
		}
	}
}

void c_shader_submission_interface_new::submit_shader_volatile_bitmap_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index)
{
	if (level_of_detail_index < m_shader_definition->levels_of_detail.count)
	{
		s_shader_postprocess_level_of_detail_new const *level_of_detail = m_shader_definition->get_level_of_detail(level_of_detail_index);

		if ((level_of_detail->available_layer_flags & FLAG(layer_index)) && layer_index < level_of_detail->layers.count)
		{
			s_tag_block_index const *layer = m_shader_definition->get_layer(level_of_detail->layers.start_index + layer_index);

			if (pass_index < layer->count)
			{
				s_tag_block_index const *pass = m_shader_definition->get_pass(layer->start_index + pass_index);

				if (implementation_index < pass->count)
				{
					s_shader_postprocess_implementation_new const *implementation = m_shader_definition->get_implementation(pass->start_index + implementation_index);

					submit_volatile_bitmaps(implementation->bitmap_transforms);
				}
			}
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_bitmaps(s_tag_block_index const &parameter_references)
{
#ifdef OPENH2_NATIVE
	/* port: validate all animated transforms before changing the bitmap state. */
	if (!parameter_references.count)
		return;
	if (!cache_file_tag_block_valid<s_shader_postprocess_animated_parameter_reference>(m_shader_definition->animated_parameter_references) ||
		parameter_references.start_index + parameter_references.count > m_shader_definition->animated_parameter_references.count ||
		!cache_file_tag_block_valid<s_shader_postprocess_animated_parameter>(m_shader_definition->parameters) ||
		!cache_file_tag_block_valid<s_shader_postprocess_overlay_reference>(m_shader_definition->overlay_references) ||
		!cache_file_tag_block_valid<s_shader_postprocess_overlay_new>(m_shader_definition->overlays))
		throw std::runtime_error("invalid bitmap transform tables");
	for (long index = 0; index < parameter_references.count; index++)
	{
		s_shader_postprocess_animated_parameter_reference const *binding = m_shader_definition->get_parameter_reference(parameter_references.start_index + index);
		if (binding->bitmap.transform_index >= NUMBEROF(m_bitmaps) || binding->bitmap.parameter_index >= m_shader_definition->parameters.count)
			throw std::runtime_error("invalid bitmap parameter");

		s_tag_block_index const &overlays = m_shader_definition->get_parameter(binding->bitmap.parameter_index)->overlay_references;
		if (overlays.count && overlays.start_index + overlays.count > m_shader_definition->overlay_references.count)
			throw std::runtime_error("invalid bitmap overlay range");
		for (long j = 0; j < overlays.count; j++)
		{
			s_shader_postprocess_overlay_reference const *overlay = m_shader_definition->get_overlay_reference(overlays.start_index + j);
			if (overlay->overlay_index < 0 || overlay->overlay_index >= m_shader_definition->overlays.count ||
				overlay->type < 0 || overlay->type >= (long)NUMBEROF(m_bitmaps[0].transform))
				throw std::runtime_error("invalid bitmap transform");
		}
	}
#endif
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->bitmap.parameter_index);
#ifdef OPENH2_NATIVE
			/* port: an empty transform list has no first overlay. */
			if (!parameter->overlay_references.count)
			{
				reference++;
				continue;
			}
#endif
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);

			for (long j = 0; j < parameter->overlay_references.count; j++)
			{
				s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);
				m_bitmaps[reference->bitmap.transform_index].transform[overlay_reference->type] = overlay_value;
				overlay_reference++;
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_pixel_constants(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->pixel_constant.parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			real_vector4d real_constant = { 0.0f, 0.0f, 0.0f, 0.0f };

			build_constant(overlay, reference->pixel_constant.component_mask, reference->pixel_constant.value_function, &real_constant);
			real_constant.i = PIN(real_constant.i, 0.0f, 1.0f);
			real_constant.j = PIN(real_constant.j, 0.0f, 1.0f);
			real_constant.k = PIN(real_constant.k, 0.0f, 1.0f);
			real_constant.l = PIN(real_constant.l, 0.0f, 1.0f);

			real_argb_color color;

			color.red = real_constant.i;
			color.green = real_constant.j;
			color.blue = real_constant.k;
			color.alpha = real_constant.l;

			unsigned long constant = real_argb_color_to_pixel32(&color);
#ifdef OPENH2_NATIVE
			/* port: a complete shader has no fragment table. */
			s_pixel_shader_fragment const *pixel_shader_fragment = NULL;
			if (m_shader_pass_implementation->ps_fragments.count)
			{
				long index = reference->pixel_constant.fragment_index;
				if (index >= m_shader_pass_implementation->ps_fragments.count)
					throw std::runtime_error("invalid animated pixel fragment");
				pixel_shader_fragment = m_shader_pass_definition->get_ps_fragment(m_shader_pass_implementation->ps_fragments.start_index + index);
			}
#else
			s_pixel_shader_fragment const *fragments = m_shader_pass_definition->get_ps_fragment(m_shader_pass_implementation->ps_fragments.start_index);
			s_pixel_shader_fragment const *pixel_shader_fragment = &fragments[reference->pixel_constant.fragment_index];
#endif

			if (m_shader_pass_implementation->ps_fragments.count == 0 || pixel_shader_fragment->switch_parameter_index == NONE || reference->pixel_constant.permutation_index == m_switch_externs[pixel_shader_fragment->switch_parameter_index])
			{
				unsigned long mask = component_masks[reference->pixel_constant.component_mask];

				if (reference->pixel_constant.combiner_stage_index != k_final_combiner_index)
				{
					long stage_index = reference->pixel_constant.combiner_stage_index;

					if (m_shader_pass_implementation->ps_fragments.count > 0)
					{
						stage_index += m_fragment_first_stages[reference->pixel_constant.fragment_index];
					}
#ifdef OPENH2_NATIVE
					/* port: include the active fragment offset for animated constants. */
					check_pixel_constant_stage(stage_index);
#endif

					if (reference->pixel_constant.constant_index == 0)
					{
						SET_MASKED_BITS(m_pixel_shader.PSConstant0[stage_index], mask, constant);
						SET_FLAG(m_dirty_pixel_constants[0], stage_index, true);
					}
					else
					{
						SET_MASKED_BITS(m_pixel_shader.PSConstant1[stage_index], mask, constant);
						SET_FLAG(m_dirty_pixel_constants[1], stage_index, true);
					}
				}
				else
				{
					if (reference->pixel_constant.constant_index == 0)
					{
						SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant0, mask, constant);
						SET_FLAG(m_dirty_pixel_constants[0], k_final_combiner_index, true);
					}
					else
					{
						SET_MASKED_BITS(m_pixel_shader.PSFinalCombinerConstant1, mask, constant);
						SET_FLAG(m_dirty_pixel_constants[1], k_final_combiner_index, true);
					}
				}
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_vertex_constants(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);
		real_vector4d *vertex_registers[2] = { m_vn_constants, m_cn_constants };
		unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->vertex_constant.parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			real_vector4d *constant = &vertex_registers[reference->vertex_constant.register_bank][reference->vertex_constant.constant_index];

			if (reference->vertex_constant.component_mask < _shader_component_mask_x_uniform_scale)
			{
				build_constant(overlay, reference->vertex_constant.component_mask, 0, constant);
			}
			else
			{
				build_bitmap_constant(reference->vertex_constant.transform_index, reference->vertex_constant.component_mask, reference->vertex_constant.texture_stage_index, constant);
			}

			SET_FLAG(*dirty_constants[reference->vertex_constant.register_bank], reference->vertex_constant.constant_index, true);
			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_render_states(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->render_state.parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			s_state_constant const *state_constant = &render_state_constants[reference->render_state.render_state];

			match_assert(THIS_FILE, 2647, state_constant->state_index==reference->render_state.render_state);

			if (reference->render_state.parameter_type == _shader_parameter_type_value)
			{
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, *(DWORD *)&overlay_value);
					break;
				case _state_constant_parameter_type_color:
				{
					unsigned long color = real_alpha_to_pixel32(overlay_value);
					unsigned long previous_value;

					D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &previous_value);
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(color, previous_value));
					break;
				}
				case _state_constant_parameter_type_long:
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, real_to_long_round(overlay_value));
					break;
				}
			}
			else
			{
				match_assert(THIS_FILE, 2680, reference->render_state.parameter_type==_shader_parameter_type_color);
				match_assert(THIS_FILE, 2681, state_constant->parameter_type==_state_constant_parameter_type_color);

				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);
				unsigned long color = overlay->function.evaluate_color(overlay_value);
				unsigned long previous_value;

				D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &previous_value);
				D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(previous_value, color));
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_texture_states(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->texture_state.parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			s_state_constant const *state_constant = &texture_state_constants[reference->texture_state.texture_state];

			match_assert(THIS_FILE, 2711, state_constant->state_index==reference->texture_state.texture_state);

			if (reference->texture_state.parameter_type == _shader_parameter_type_value)
			{
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					D3DDevice::SetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, *(DWORD *)&overlay_value);
					break;
				case _state_constant_parameter_type_color:
				{
					unsigned long color = real_alpha_to_pixel32(overlay_value);
					unsigned long previous_value;

					D3DDevice::GetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &previous_value);
					D3DDevice::SetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(color, previous_value));
					break;
				}
				case _state_constant_parameter_type_long:
					D3DDevice::SetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, real_to_long_round(overlay_value));
					break;
				}
			}
			else
			{
				match_assert(THIS_FILE, 2742, reference->texture_state.parameter_type==_shader_parameter_type_color);
				match_assert(THIS_FILE, 2743, state_constant->parameter_type==_state_constant_parameter_type_color);

				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);
				unsigned long color = overlay->function.evaluate_color(overlay_value);
				unsigned long previous_value;

				D3DDevice::GetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &previous_value);
				D3DDevice::SetTextureStageState(reference->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(previous_value, color));
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_render_states(s_tag_block_index const &render_states)
{
	s_render_state const *render_state = m_shader_pass_definition->get_render_state(render_states.start_index);

	for (long i = 0; i < render_states.count; i++)
	{
		D3DDevice::SetRenderStateNotInline((D3DRENDERSTATETYPE)render_state->state_index, render_state->value);
		render_state++;
	}
}

void c_shader_submission_interface_new::submit_texture_states(s_tag_block_index const &texture_states)
{
	s_shader_pass_postprocess_texture_state const *texture_state = m_shader_pass_definition->get_texture_state(texture_states.start_index);

	for (long i = 0; i < texture_states.count; i++)
	{
		unsigned long stage = i;

		D3DDevice::SetTextureStageState(stage, D3DTSS_ADDRESSU, texture_state->address_u);
		D3DDevice::SetTextureStageState(stage, D3DTSS_ADDRESSV, texture_state->address_v);
		D3DDevice::SetTextureStageState(stage, D3DTSS_ADDRESSW, texture_state->address_w);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MAGFILTER, texture_state->magnification_filter);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MINFILTER, texture_state->minification_filter);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MIPFILTER, texture_state->mipmap_filter);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MIPMAPLODBIAS, texture_state->mipmap_lod_bias);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MAXMIPLEVEL, texture_state->maximum_mipmap_level);
		D3DDevice::SetTextureStageState(stage, D3DTSS_MAXANISOTROPY, texture_state->maximum_anisotropy);
		D3DDevice::SetTextureStageState(stage, D3DTSS_COLORKEYOP, texture_state->color_key_operation);
		D3DDevice::SetTextureStageState(stage, D3DTSS_COLORSIGN, texture_state->color_sign);
		D3DDevice::SetTextureStageState(stage, D3DTSS_ALPHAKILL, texture_state->alpha_kill);
		D3DDevice::SetTextureStageState(stage, D3DTSS_BORDERCOLOR, texture_state->border_color);
		D3DDevice::SetTextureStageState(stage, D3DTSS_COLORKEYCOLOR, texture_state->color_key_color);
		texture_state++;
	}
}

void c_shader_submission_interface_new::submit_textures(s_tag_block_index const &textures)
{
#ifdef OPENH2_NATIVE
	/* port: a stage can take a local bitmap or an external texture. */
	if (!textures.count)
		return;
	if (!cache_file_tag_block_valid<s_shader_pass_postprocess_texture_new>(m_shader_pass_definition->textures) ||
		textures.start_index + textures.count > m_shader_pass_definition->textures.count)
		throw std::runtime_error("invalid shader texture table");
	for (long index = 0; index < textures.count; index++)
	{
		s_shader_pass_postprocess_texture_new const *binding = m_shader_pass_definition->get_texture(textures.start_index + index);
		if (binding->texture_stage_index >= NUMBEROF(m_textures) ||
			binding->bitmap_parameter_index < NONE || binding->bitmap_parameter_index >= (long)NUMBEROF(m_bitmaps))
			throw std::runtime_error("invalid shader texture mapping");
	}
#endif
	s_shader_pass_postprocess_texture_new const *texture = m_shader_pass_definition->get_texture(textures.start_index);

	for (long i = 0; i < textures.count; i++)
	{
		if (texture->bitmap_parameter_index != NONE)
		{
			m_textures[texture->texture_stage_index] = m_bitmaps[texture->bitmap_parameter_index];

			if (TEST_FLAG(texture->flags, _shader_pass_texture_linear_dimensions_bit) && m_bitmaps[texture->bitmap_parameter_index].bitmap_group_index != NONE)
			{
				bitmap_group const *group = bitmap_group_get(m_bitmaps[texture->bitmap_parameter_index].bitmap_group_index);

				if (group->bitmaps.count > m_bitmaps[texture->bitmap_parameter_index].bitmap_index)
				{
					bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, real_to_long_floor(m_bitmaps[texture->bitmap_parameter_index].bitmap_index), bitmap_data);

					if (TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
					{
						m_bitmaps[texture->bitmap_parameter_index].width = bitmap->width;
						m_bitmaps[texture->bitmap_parameter_index].height = bitmap->height;
					}
				}
			}

			SET_BIT(m_dirty_textures, texture->texture_stage_index, true);
		}
		else
		{
			switch (texture->texture_extern_index)
			{
			case _shader_texture_extern_none:
				m_textures[texture->texture_stage_index].bitmap_group_index = NONE;
				break;

			case _shader_texture_extern_lightmap:
				if (rasterizer_lightmaps_available() && global_rasterizer_state.lightmap_bitmap_index != NONE)
				{
					structure_lightmap const *lightmap = global_structure_lightmap_get();
					structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

					if (m_textures[texture->texture_stage_index].bitmap_group_index != lightmap_group->bitmap_group.index ||
						m_textures[texture->texture_stage_index].bitmap_index != global_rasterizer_state.lightmap_bitmap_index)
					{
						bitmap_group const *group = bitmap_group_get(lightmap_group->bitmap_group.index);
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, global_rasterizer_state.lightmap_bitmap_index, bitmap_data);

						m_textures[texture->texture_stage_index].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
						m_textures[texture->texture_stage_index].bitmap_group_index = lightmap_group->bitmap_group.index;
						m_textures[texture->texture_stage_index].bitmap_index = global_rasterizer_state.lightmap_bitmap_index;
						m_textures[texture->texture_stage_index].log_bitmap_dimension = log((real)MAX(bitmap->width, bitmap->height)) * k_natural_log_2;
					}

					SET_BIT(m_dirty_textures, texture->texture_stage_index, true);
				}
				else
				{
					/* an original bug: mipmap_lod is not reset, so submit_dirty_bitmaps can leave the previous texture of the stage in place */
					m_textures[texture->texture_stage_index].bitmap_group_index = global_rasterizer_data->default_textures[_bitmap_type_2d].index;
				}
				break;

			default:
				m_textures[texture->texture_stage_index].bitmap_group_index = NONE;
				submit_extern_texture(
					texture->texture_stage_index,
					texture->texture_extern_index,
					&m_textures[texture->texture_stage_index].width,
					&m_textures[texture->texture_stage_index].height);
				break;
			}
		}

		texture++;
	}
}

void c_shader_submission_interface_new::submit_dirty_vn_constants()
{
	unsigned long dirty_constants = m_dirty_vn_constants;

	while (dirty_constants)
	{
		long constant_index = least_significant_bit(dirty_constants);

		D3DDevice::SetVertexData4f(
			constant_index,
			m_vn_constants[constant_index].i,
			m_vn_constants[constant_index].j,
			m_vn_constants[constant_index].k,
			m_vn_constants[constant_index].l);
		SET_BIT(dirty_constants, constant_index, false);
		SET_BIT(m_dirty_vn_constants, constant_index, false);
	}
}

void c_shader_submission_interface_new::submit_dirty_cn_constants()
{
	unsigned long dirty_constants = m_dirty_cn_constants;

	while (dirty_constants)
	{
		long constant_index = least_significant_bit(dirty_constants);

		/* The registers start at -96, so these are the constants from c18 on. */
		D3DDevice::SetVertexShaderConstantFast(constant_index + k_first_cn_constant, &m_cn_constants[constant_index], 1);
		SET_BIT(dirty_constants, constant_index, false);
		SET_BIT(m_dirty_cn_constants, constant_index, false);
	}
}

void c_shader_submission_interface_new::submit_dirty_pixel_shader_constants()
{
	bool final_constant0_dirty = TEST_BIT(m_dirty_pixel_constants[0], k_final_combiner_index);
	bool final_constant1_dirty = TEST_BIT(m_dirty_pixel_constants[1], k_final_combiner_index);

	SET_BIT(m_dirty_pixel_constants[0], k_final_combiner_index, false);
	SET_BIT(m_dirty_pixel_constants[1], k_final_combiner_index, false);

	while (m_dirty_pixel_constants[0])
	{
		long constant_index = least_significant_bit(m_dirty_pixel_constants[0]);

		SET_BIT(m_dirty_pixel_constants[0], constant_index, false);
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT0_0 + constant_index), m_pixel_shader.PSConstant0[constant_index]);
	}

	while (m_dirty_pixel_constants[1])
	{
		long constant_index = least_significant_bit(m_dirty_pixel_constants[1]);

		SET_BIT(m_dirty_pixel_constants[1], constant_index, false);
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT1_0 + constant_index), m_pixel_shader.PSConstant1[constant_index]);
	}

	if (final_constant0_dirty)
	{
		D3DDevice::SetRenderState(D3DRS_PSFINALCOMBINERCONSTANT0, m_pixel_shader.PSFinalCombinerConstant0);
	}

	if (final_constant1_dirty)
	{
		D3DDevice::SetRenderState(D3DRS_PSFINALCOMBINERCONSTANT1, m_pixel_shader.PSFinalCombinerConstant1);
	}
}

void c_shader_submission_interface_new::submit_extern_texture(long stage, long texture_extern_index, long *res_x, long *res_y)
{
	match_assert(THIS_FILE, 2962, res_x && res_y);

	*res_x = 1;
	*res_y = 1;

	switch (texture_extern_index)
	{
	case _shader_texture_extern_vector_normalization:
		rasterizer_set_texture_direct(stage, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
		break;

	case _shader_texture_extern_bump_accumulation:
		match_vwarn(THIS_FILE, 2971, true, "tag illegally accessing bump accumulation");
		rasterizer_set_target_as_texture(stage, _rasterizer_target_texture_accumulate, 0);
		break;

	case _shader_texture_extern_target_texture_accumulate:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_texture_accumulate, 0);
		rasterizer_target_get_resolution(_rasterizer_target_texture_accumulate, res_x, res_y);
		break;

	case _shader_texture_extern_utility_buffer:
		match_vwarn(THIS_FILE, 2982, false, "shader uses utility buffer but it no longer exists");
		rasterizer_submit_texture(stage, NULL);
		break;

	case _shader_texture_extern_target_frame_buffer:
		rasterizer_set_target_as_texture(stage, global_rasterizer_state.rasterizer_target, 0);
		rasterizer_target_get_resolution(global_rasterizer_state.rasterizer_target, res_x, res_y);
		break;

	case _shader_texture_extern_target_z:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_z, 0);
		rasterizer_target_get_resolution(_rasterizer_target_z, res_x, res_y);
		break;

	case _shader_texture_extern_light_falloff:
		rasterizer_set_texture_direct(stage, global_rasterizer_data->light_falloff.index, 0, 0.0f);
		break;

	case _shader_texture_extern_light_gel:
		if (!light_type_is_spherical(global_rasterizer_state.light.type) && global_rasterizer_state.light.definition)
		{
			if (TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_texture_camera_gel_bit))
			{
				submit_extern_texture(stage, _shader_texture_extern_texture_camera, res_x, res_y);
			}
			else if (global_rasterizer_state.light.definition->shader.index != NONE && !global_rasterizer_state.light_rendering_shader)
			{
				rasterizer_set_target_as_texture(stage, _rasterizer_target_auxiliary1, 0);
			}
			else
			{
				rasterizer_set_texture(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE, 0, 0.0f);
			}
		}
		else
		{
			static bool warned = false;

			if (!warned)
			{
				match_vwarn(THIS_FILE, 3030, false, "spherical light using gel texture extern! (or no light def?)");
				error(_error_silent, "WARNING spherical light using gel texture extern! (or no light def?)");
				warned = true;
			}

			rasterizer_set_texture(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, NONE, 0, 0.0f);
		}
		break;

	case _shader_texture_extern_light_falloff_or_gel:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			rasterizer_set_texture_direct(stage, global_rasterizer_data->light_falloff.index, 0, 0.0f);
		}
		else
		{
			rasterizer_set_texture(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE, 0, 0.0f);
		}
		break;

	case _shader_texture_extern_shadow_buffer:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_shadow_buffer, 0);
		rasterizer_target_get_resolution(_rasterizer_target_shadow_buffer, res_x, res_y);
		break;

	case _shader_texture_extern_target_shadow:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_shadow_primary, 0);
		rasterizer_target_get_resolution(_rasterizer_target_shadow_primary, res_x, res_y);
		break;

	case _shader_texture_extern_gradient_separate:
		rasterizer_set_texture_direct(stage, global_rasterizer_data->gradients.index, rasterizer_debug_options.linear_gradients ? 2 : 0, 0.0f);
		break;

	case _shader_texture_extern_gradient_product:
		rasterizer_set_texture_direct(stage, global_rasterizer_data->gradients.index, rasterizer_debug_options.linear_gradients ? 3 : 1, 0.0f);
		break;

	case _shader_texture_extern_hud_bitmap:
		rasterizer_set_texture_direct(stage, new_hud_global_shader_data.bitmap_group_index, new_hud_global_shader_data.bitmap_index, 0.0f);

		if (new_hud_global_shader_data.bitmap_group_index != NONE)
		{
			bitmap_group const *group = bitmap_group_get(new_hud_global_shader_data.bitmap_group_index);

			if (IN_RANGE(new_hud_global_shader_data.bitmap_index, 0, group->bitmaps.count - 1))
			{
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, new_hud_global_shader_data.bitmap_index, bitmap_data);

				*res_x = bitmap->width;
				*res_y = bitmap->height;
			}
		}
		break;

	case _shader_texture_extern_active_camo:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_active_camo, 0);
		rasterizer_target_get_resolution(_rasterizer_target_active_camo, res_x, res_y);
		break;

	case _shader_texture_extern_texture_camera:
		{
			long target = NONE;

			if (!global_window_parameters.is_texture_camera)
			{
				target = render_texture_camera_get_target();
			}

			if (target != NONE)
			{
				rasterizer_set_target_as_texture(stage, target, 0);
				rasterizer_target_get_resolution(target, res_x, res_y);
			}
			else
			{
				rasterizer_set_texture_direct(stage, global_rasterizer_data->default_textures[_bitmap_type_2d].index, 0, 0.0f);
			}
		}
		break;

	case _shader_texture_extern_water_reflection:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_water_reflection, 0);
		rasterizer_target_get_resolution(_rasterizer_target_water_reflection, res_x, res_y);
		break;

	case _shader_texture_extern_water_refraction:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_water_refraction, 0);
		rasterizer_target_get_resolution(_rasterizer_target_water_refraction, res_x, res_y);
		break;

	case _shader_texture_extern_auxiliary1:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_auxiliary1, 0);
		rasterizer_target_get_resolution(_rasterizer_target_auxiliary1, res_x, res_y);
		break;

	case _shader_texture_extern_auxiliary2:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_sun_glow_secondary, 0);
		rasterizer_target_get_resolution(_rasterizer_target_sun_glow_secondary, res_x, res_y);
		break;

	case _shader_texture_extern_particle_distortion:
		rasterizer_set_target_as_texture(stage, _rasterizer_target_particle_distortion, 0);
		rasterizer_target_get_resolution(_rasterizer_target_particle_distortion, res_x, res_y);
		break;

	case _shader_texture_extern_convolution1:
	case _shader_texture_extern_convolution2:
		{
			long convolution_target_index = texture_extern_index - _shader_texture_extern_convolution1;
			long convolution_target = global_rasterizer_state.convolution_targets[convolution_target_index];

			match_assert(THIS_FILE, 3166, IN_RANGE(convolution_target_index, 0, 1));

			if (convolution_target == _rasterizer_target_convolution0 ||
				convolution_target == _rasterizer_target_convolution1 ||
				convolution_target == _rasterizer_target_convolution2)
			{
				rasterizer_set_target_as_texture(stage, convolution_target, 0);
				rasterizer_target_get_resolution(convolution_target, res_x, res_y);
			}
			else
			{
				rasterizer_set_target_as_texture(stage, _rasterizer_target_texture_accumulate, 0);
			}
		}
		break;

	case _shader_texture_extern_active_camo_bump:
		{
			match_assert(THIS_FILE, 3184, m_extern_shader_index!=NONE);

			s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, m_extern_shader_index);
			s_shader_postprocess_definition_new const *definition = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
			long bitmap_index = definition->get_bitmap_property(_shader_bitmap_property_active_camo_bump_map)->bitmap_index;

			if (bitmap_index == NONE)
			{
				shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, global_rasterizer_data->default_shader.index);
				definition = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, 0, s_shader_postprocess_definition_new);
				bitmap_index = definition->get_bitmap_property(_shader_bitmap_property_active_camo_bump_map)->bitmap_index;
			}

			match_assert(THIS_FILE, 3195, bitmap_index!=NONE);

			rasterizer_set_texture_direct(stage, definition->get_bitmap(bitmap_index)->bitmap_group_index, definition->get_bitmap(bitmap_index)->bitmap_index, 0.0f);
		}
		break;

	case _shader_texture_extern_first_person_scope:
		if (global_rasterizer_state.first_person)
		{
			rasterizer_set_target_as_texture(stage, _rasterizer_target_sun_glow_primary, 0);
			rasterizer_target_get_resolution(_rasterizer_target_sun_glow_primary, res_x, res_y);
		}
		else
		{
			rasterizer_set_texture(stage, _bitmap_type_2d, _bitmap_usage_additive, NONE, 0, 0.0f);
			*res_x = 4;
			*res_y = 4;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 3220);
	}
}

void c_shader_submission_interface_new::submit_pass_vertex_constants(s_tag_block_index const &externs)
{
	real_vector4d *constant_banks[2] = { m_vn_constants, m_cn_constants };
	unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };
	s_shader_pass_postprocess_extern_new const *pass_extern = m_shader_pass_definition->get_extern(externs.start_index);

	for (long i = 0; i < externs.count; i++)
	{
		build_extern_constant(
			&constant_banks[pass_extern->vertex_constant.register_bank][pass_extern->vertex_constant.constant_index],
			pass_extern->vertex_constant.extern_index,
			pass_extern->vertex_constant.component_mask,
			pass_extern->vertex_constant.texture_stage_index,
			0);
		SET_BIT(*dirty_constants[pass_extern->vertex_constant.register_bank], pass_extern->vertex_constant.constant_index, true);
		pass_extern++;
	}
}

void c_shader_submission_interface_new::submit_pass_pixel_constants(s_tag_block_index const &externs)
{
	s_shader_pass_postprocess_extern_new const *pass_extern = m_shader_pass_definition->get_extern(externs.start_index);
	real_vector4d constant = { 0.0f, 0.0f, 0.0f, 0.0f };

	if (m_shader_pass_implementation->ps_fragments.count == 0)
	{
		for (long i = 0; i < externs.count; i++)
		{
			unsigned long component_mask = component_masks[pass_extern->pixel_constant.component_mask];
			real_argb_color color;
			unsigned long pixel_constant;

			build_extern_constant(
				&constant,
				pass_extern->pixel_constant.extern_index,
				pass_extern->pixel_constant.component_mask,
				0,
				pass_extern->pixel_constant.value_function);

			if (pass_extern->pixel_constant.scale_bias)
			{
				constant.i = constant.i * 0.5f + 0.5f;
				constant.j = constant.j * 0.5f + 0.5f;
				constant.k = constant.k * 0.5f + 0.5f;
				constant.l = constant.l * 0.5f + 0.5f;
			}

			constant.i = PIN(constant.i, 0.0f, 1.0f);
			constant.j = PIN(constant.j, 0.0f, 1.0f);
			constant.k = PIN(constant.k, 0.0f, 1.0f);
			constant.l = PIN(constant.l, 0.0f, 1.0f);
			color.red = constant.i;
			color.green = constant.j;
			color.blue = constant.k;
			color.alpha = constant.l;
			pixel_constant = real_argb_color_to_pixel32(&color);

			if (pass_extern->pixel_constant.combiner_stage_index != k_final_combiner_index)
			{
#ifdef OPENH2_NATIVE
				/* port: use only regular pixel constant slots here. */
				check_pixel_constant_stage(pass_extern->pixel_constant.combiner_stage_index);
#endif
				if (pass_extern->pixel_constant.constant_index == 0)
				{
					m_pixel_shader.PSConstant0[pass_extern->pixel_constant.combiner_stage_index] =
						(m_pixel_shader.PSConstant0[pass_extern->pixel_constant.combiner_stage_index] & ~component_mask) | (pixel_constant & component_mask);
					SET_BIT(m_dirty_pixel_constants[0], pass_extern->pixel_constant.combiner_stage_index, true);
				}
				else
				{
					m_pixel_shader.PSConstant1[pass_extern->pixel_constant.combiner_stage_index] =
						(m_pixel_shader.PSConstant1[pass_extern->pixel_constant.combiner_stage_index] & ~component_mask) | (pixel_constant & component_mask);
					SET_BIT(m_dirty_pixel_constants[1], pass_extern->pixel_constant.combiner_stage_index, true);
				}
			}
			else
			{
				if (pass_extern->pixel_constant.constant_index == 0)
				{
					m_pixel_shader.PSFinalCombinerConstant0 = (m_pixel_shader.PSFinalCombinerConstant0 & ~component_mask) | (pixel_constant & component_mask);
					SET_BIT(m_dirty_pixel_constants[0], k_final_combiner_index, true);
				}
				else
				{
					m_pixel_shader.PSFinalCombinerConstant1 = (m_pixel_shader.PSFinalCombinerConstant1 & ~component_mask) | (pixel_constant & component_mask);
					SET_BIT(m_dirty_pixel_constants[1], k_final_combiner_index, true);
				}
			}

			pass_extern++;
		}
	}
	else
	{
		s_pixel_shader_fragment const *fragments = m_shader_pass_definition->get_ps_fragment(m_shader_pass_implementation->ps_fragments.start_index);

		for (long i = 0; i < externs.count; i++)
		{
#ifdef OPENH2_NATIVE
			/* port: fragment indices are local to this implementation. */
			if (pass_extern->pixel_constant.fragment_index >= m_shader_pass_implementation->ps_fragments.count)
				throw std::runtime_error("invalid pixel constant fragment");
#endif
			match_assert(THIS_FILE, 3317, pass_extern->pixel_constant.fragment_index>=0 && pass_extern->pixel_constant.fragment_index<m_shader_pass_implementation->ps_fragments.count);

			s_pixel_shader_fragment const *fragment = &fragments[pass_extern->pixel_constant.fragment_index];

			if (fragment->switch_parameter_index == NONE || pass_extern->pixel_constant.permutation_index == m_switch_externs[fragment->switch_parameter_index])
			{
				unsigned long component_mask = component_masks[pass_extern->pixel_constant.component_mask];
				real_argb_color color;
				unsigned long pixel_constant;

				build_extern_constant(
					&constant,
					pass_extern->pixel_constant.extern_index,
					pass_extern->pixel_constant.component_mask,
					0,
					pass_extern->pixel_constant.value_function);

				if (pass_extern->pixel_constant.scale_bias)
				{
					constant.i = constant.i * 0.5f + 0.5f;
					constant.j = constant.j * 0.5f + 0.5f;
					constant.k = constant.k * 0.5f + 0.5f;
					constant.l = constant.l * 0.5f + 0.5f;
				}

				constant.i = PIN(constant.i, 0.0f, 1.0f);
				constant.j = PIN(constant.j, 0.0f, 1.0f);
				constant.k = PIN(constant.k, 0.0f, 1.0f);
				constant.l = PIN(constant.l, 0.0f, 1.0f);
				color.red = constant.i;
				color.green = constant.j;
				color.blue = constant.k;
				color.alpha = constant.l;
				pixel_constant = real_argb_color_to_pixel32(&color);

				if (pass_extern->pixel_constant.combiner_stage_index != k_final_combiner_index)
				{
					long stage_index = pass_extern->pixel_constant.combiner_stage_index + m_fragment_first_stages[pass_extern->pixel_constant.fragment_index];
#ifdef OPENH2_NATIVE
					/* port: check the resolved stage for the active permutation. */
					check_pixel_constant_stage(stage_index);
#endif

					if (pass_extern->pixel_constant.constant_index == 0)
					{
						m_pixel_shader.PSConstant0[stage_index] = (m_pixel_shader.PSConstant0[stage_index] & ~component_mask) | (pixel_constant & component_mask);
						SET_BIT(m_dirty_pixel_constants[0], stage_index, true);
					}
					else
					{
						m_pixel_shader.PSConstant1[stage_index] = (m_pixel_shader.PSConstant1[stage_index] & ~component_mask) | (pixel_constant & component_mask);
						SET_BIT(m_dirty_pixel_constants[1], stage_index, true);
					}
				}
				else
				{
					if (pass_extern->pixel_constant.constant_index == 0)
					{
						m_pixel_shader.PSFinalCombinerConstant0 = (m_pixel_shader.PSFinalCombinerConstant0 & ~component_mask) | (pixel_constant & component_mask);
						SET_BIT(m_dirty_pixel_constants[0], k_final_combiner_index, true);
					}
					else
					{
						m_pixel_shader.PSFinalCombinerConstant1 = (m_pixel_shader.PSFinalCombinerConstant1 & ~component_mask) | (pixel_constant & component_mask);
						SET_BIT(m_dirty_pixel_constants[1], k_final_combiner_index, true);
					}
				}
			}

			pass_extern++;
		}
	}
}

void c_shader_submission_interface_new::submit_pass_render_states(s_tag_block_index const &externs)
{
	if (externs.count > 0)
	{
		s_shader_pass_postprocess_extern_new const *extern_state = m_shader_pass_definition->get_extern(externs.start_index);

		for (long i = 0; i < externs.count; i++)
		{
			s_state_constant const *state_constant = &render_state_constants[extern_state->render_state.render_state];

			match_assert(THIS_FILE, 3395, state_constant->state_index==extern_state->render_state.render_state);

			if (extern_state->render_state.parameter_type == _shader_parameter_type_value)
			{
				real value = m_value_externs[extern_state->render_state.extern_index];

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, *(unsigned long *)&value);
					break;

				case _state_constant_parameter_type_color:
					{
						unsigned long pixel = real_alpha_to_pixel32(value);
						unsigned long old_pixel;

						D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &old_pixel);
						D3DDevice::SetRenderState(
							(D3DRENDERSTATETYPE)state_constant->state,
							PIXEL32_FROM_ALPHA_AND_COLOR(pixel, old_pixel));
					}
					break;

				case _state_constant_parameter_type_long:
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state_constant->state, real_to_long_round(value));
					break;
				}
			}
			else
			{
				match_assert(THIS_FILE, 3427, extern_state->render_state.parameter_type==_shader_parameter_type_color);
				match_assert(THIS_FILE, 3428, state_constant->parameter_type==_state_constant_parameter_type_color);

				unsigned long pixel = real_rgb_color_to_pixel32(&m_color_externs[extern_state->render_state.extern_index]);
				unsigned long old_pixel;

				D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_constant->state, &old_pixel);
				D3DDevice::SetRenderState(
					(D3DRENDERSTATETYPE)state_constant->state,
					PIXEL32_FROM_ALPHA_AND_COLOR(old_pixel, pixel));
			}

			extern_state++;
		}
	}
}

void c_shader_submission_interface_new::submit_pass_texture_states(s_tag_block_index const &externs)
{
	if (externs.count > 0)
	{
		s_shader_pass_postprocess_extern_new const *extern_state = m_shader_pass_definition->get_extern(externs.start_index);

		for (long i = 0; i < externs.count; i++)
		{
			s_state_constant const *state_constant = &texture_state_constants[extern_state->texture_state.texture_state];

			match_assert(THIS_FILE, 3453, state_constant->state_index==extern_state->texture_state.texture_state);

			if (extern_state->texture_state.parameter_type == _shader_parameter_type_value)
			{
				real value = m_value_externs[extern_state->texture_state.extern_index];

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					D3DDevice::SetTextureStageState(extern_state->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, *(unsigned long *)&value);
					break;

				case _state_constant_parameter_type_color:
					{
						unsigned long pixel = real_alpha_to_pixel32(value);
						unsigned long old_pixel;

						D3DDevice::GetTextureStageState(extern_state->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &old_pixel);
						D3DDevice::SetTextureStageState(
							extern_state->texture_state.texture_stage_index,
							(D3DTEXTURESTAGESTATETYPE)state_constant->state,
							PIXEL32_FROM_ALPHA_AND_COLOR(pixel, old_pixel));
					}
					break;

				case _state_constant_parameter_type_long:
					D3DDevice::SetTextureStageState(extern_state->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, real_to_long_round(value));
					break;
				}
			}
			else
			{
				match_assert(THIS_FILE, 3483, extern_state->texture_state.parameter_type==_shader_parameter_type_color);
				match_assert(THIS_FILE, 3484, state_constant->parameter_type==_state_constant_parameter_type_color);

				unsigned long pixel = real_rgb_color_to_pixel32(&m_color_externs[extern_state->texture_state.extern_index]);
				unsigned long old_pixel;

				D3DDevice::GetTextureStageState(extern_state->texture_state.texture_stage_index, (D3DTEXTURESTAGESTATETYPE)state_constant->state, &old_pixel);
				D3DDevice::SetTextureStageState(
					extern_state->texture_state.texture_stage_index,
					(D3DTEXTURESTAGESTATETYPE)state_constant->state,
					PIXEL32_FROM_ALPHA_AND_COLOR(old_pixel, pixel));
			}

			extern_state++;
		}
	}
}

void c_shader_submission_interface_new::signal_object_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_object_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_object_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_object_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_light_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_light_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_light_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_light_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_object_lighting_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_object_lighting_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_object_lighting_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_object_lighting_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_view_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_view_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_view_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_view_switch_externs[vector_index];
	}
}

void c_shader_submission_interface_new::signal_extern_shader_has_changed(long extern_shader_index)
{
	m_extern_shader_index = extern_shader_index;
}

void c_shader_submission_interface_new::dirty_shader_externs()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_shader_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_shader_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_shader_switch_externs[vector_index];
	}
}

void c_shader_submission_interface_new::update_dirty_externs()
{
	unsigned long dirty_active_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long dirty_active_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long dirty_active_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];

	csmemset(m_changed_switch_externs, 0, sizeof(m_changed_switch_externs));

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		dirty_active_value_externs[vector_index] = m_dirty_value_externs[vector_index] & m_active_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		dirty_active_color_externs[vector_index] = m_dirty_color_externs[vector_index] & m_active_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		dirty_active_switch_externs[vector_index] = m_dirty_switch_externs[vector_index] & m_active_switch_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_value_externs[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_value_externs[extern_index] = rasterizer_get_shader_value_extern(extern_index);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_value_externs, extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_color_externs[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			rasterizer_get_shader_color_extern(extern_index, &m_color_externs[extern_index]);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_color_externs, extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		unsigned long dirty_flags = dirty_active_switch_externs[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = least_significant_bit(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_switch_externs[extern_index] = rasterizer_get_shader_switch_extern(extern_index, m_template_level_of_detail->available_layer_flags);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(m_dirty_switch_externs, extern_index, false);
			BIT_VECTOR_SET_FLAG(m_changed_switch_externs, extern_index, true);
		}
	}
}

void c_shader_submission_interface_new::submit_pixel_shader()
{
	D3DDevice::SetPixelShaderProgram(&m_pixel_shader);
	m_pixel_shader_is_new = false;
}

void c_shader_submission_interface_new::submit_dirty_bitmaps()
{
	unsigned long dirty_textures = m_dirty_textures;

	match_assert(THIS_FILE, 3615, m_shader_pass_implementation!=NULL);

	while (dirty_textures != 0)
	{
		long stage = least_significant_bit(dirty_textures);
		s_shader_bitmap_state *texture = &m_textures[stage];

		if (texture->bitmap_group_index != NONE)
		{
			long bitmap_index = 0;
			real mipmap_lod = 0.0f;

			if (!realcmp(texture->bitmap_index, 0.0f))
			{
				bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, texture->bitmap_group_index);

				bitmap_index = real_to_long_floor(fmodf(texture->bitmap_index, (real)group->bitmaps.count));
			}

			if (!TEST_FLAG(texture->flags, _shader_bitmap_state_highest_detail_bit))
			{
				mipmap_lod = calculate_desired_mipmap_lod(texture->log_bitmap_dimension);
			}

			long mipmap_index = real_to_long_floor(mipmap_lod);
			mipmap_index = (long)PIN((real)mipmap_index, k_minimum_mipmap_lod, k_maximum_mipmap_lod);

			if (texture->mipmap_lod > (real)mipmap_index)
			{
				rasterizer_set_texture_direct((short)stage, texture->bitmap_group_index, (short)bitmap_index, mipmap_lod);
				texture->mipmap_lod = (real)mipmap_index;
			}
		}

		SET_FLAG(dirty_textures, stage, false);
	}
}

real c_shader_submission_interface_new::evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period)
{
	real input = 0.0f;
	real range = 0.0f;

	if (global_rasterizer_state.extern_info != NULL && global_rasterizer_state.extern_info->context_interface != NULL)
	{
		input = global_rasterizer_state.extern_info->context_interface(global_rasterizer_state.extern_info->context, input_name);
		range = global_rasterizer_state.extern_info->context_interface(global_rasterizer_state.extern_info->context, range_name);
	}

	match_assert(THIS_FILE, 3671, function!=NULL);

	if (input_name == _string_id_empty_string)
	{
		input = global_frame_parameters.time / time_period;

		if (function->get_function_type() != c_function_definition::_function_type_periodic)
		{
			input = fmodf(input, 1.0f);
		}
	}

	return function->evaluate(input, range);
}

bool c_shader_submission_interface_new::build_extern_constant(real_vector4d *constant, long extern_index, long destination_mask, long texture_stage_index, long value_function)
{
	bool result = true;

	if (destination_mask < _shader_component_mask_xyz_rgb_color)
	{
		real value = m_value_externs[extern_index];

		switch (value_function)
		{
		case _shader_value_function_one_minus:
			value = 1.0f - value;
			break;
		case _shader_value_function_cosine:
			value = PIN(cosine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_cosine:
			value = PIN(0.5f - cosine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_sine:
			value = PIN(sine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_sine:
			value = PIN(0.5f - sine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		}

		constant->n[destination_mask] = value;
		result = true;
	}
	else if (destination_mask == _shader_component_mask_xyz_rgb_color)
	{
		constant->i = m_color_externs[extern_index].red;
		constant->j = m_color_externs[extern_index].green;
		constant->k = m_color_externs[extern_index].blue;
	}
	else
	{
		real scale_x = 1.0f;
		real scale_y = 1.0f;

		result = true;

		if (texture_stage_index != 0)
		{
			scale_x *= m_textures[texture_stage_index - 1].width;
			scale_y *= m_textures[texture_stage_index - 1].height;
		}

		switch (destination_mask)
		{
		case _shader_component_mask_x_uniform_scale:
		case _shader_component_mask_y_uniform_scale:
		case _shader_component_mask_z_uniform_scale:
		case _shader_component_mask_w_uniform_scale:
			constant->n[destination_mask - _shader_component_mask_x_uniform_scale] = scale_x;
			break;
		case _shader_component_mask_xy_2d_scale:
			constant->i = scale_x;
			constant->j = scale_y;
			break;
		case _shader_component_mask_zw_2d_scale:
			constant->k = scale_x;
			constant->l = scale_y;
			break;
		case _shader_component_mask_xy_2d_translation:
			constant->i = 0.0f;
			constant->j = 0.0f;
			break;
		case _shader_component_mask_zw_2d_translation:
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			constant->i = scale_x;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			constant->i = scale_x;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			constant->i = 0.0f;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyz_3d_scale:
			constant->i = scale_x;
			constant->j = scale_y;
			constant->k = 1.0f;
			break;
		case _shader_component_mask_xyz_3d_translation:
			constant->i = 0.0f;
			constant->j = 0.0f;
			constant->k = 0.0f;
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
			constant->i = scale_x;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
			constant->i = 0.0f;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			constant->i = 0.0f;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		default:
			match_unreachable(THIS_FILE, 3815);
		}
	}

	return result;
}

bool c_shader_submission_interface_new::build_constant(s_shader_postprocess_overlay_new const *overlay, long destination_mask, long value_function, real_vector4d *constant)
{
	real normalized_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

	match_assert(THIS_FILE, 3830, destination_mask<k_number_of_shader_pass_pixel_shader_constant_component_masks);

	if (destination_mask != _shader_component_mask_xyz_rgb_color)
	{
		real value = overlay->function.map_to_output_range(normalized_value);

		switch (value_function)
		{
		case _shader_value_function_one_minus:
			value = 1.0f - value;
			break;
		case _shader_value_function_cosine:
			value = PIN(cosine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_cosine:
			value = PIN(0.5f - cosine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_sine:
			value = PIN(sine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_sine:
			value = PIN(0.5f - sine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		}

		constant->n[destination_mask] = value;
	}
	else
	{
		real_rgb_color color;

		overlay->function.evaluate_color(normalized_value, &color);
		constant->i = color.red;
		constant->j = color.green;
		constant->k = color.blue;
	}

	return true;
}

bool c_shader_submission_interface_new::build_bitmap_constant(long bitmap_index, long destination_mask, long texture_stage_index, real_vector4d *constant)
{
	s_shader_bitmap_state const *transform = &m_bitmaps[bitmap_index];
	real_matrix4x3 matrix;
	real sin_theta = 0.0f;
	real cos_theta = 1.0f;
	real scale_x = transform->scale.i;
	real scale_y = transform->scale.j;

	csmemset(&matrix, 0, sizeof(matrix));

	if (!realcmp(transform->rotation, 0.0f))
	{
		sin_theta = sine(transform->rotation * k_2pi);
		cos_theta = cosine(transform->rotation * k_2pi);
	}

	matrix.forward.i = scale_x * cos_theta;
	matrix.left.i = -scale_x * sin_theta;
	matrix.position.x = (1.0f - cos_theta + sin_theta) * scale_x * 0.5f + transform->translation.i;
	matrix.forward.j = scale_y * sin_theta;
	matrix.left.j = scale_y * cos_theta;
	matrix.position.y = (1.0f - cos_theta - sin_theta) * scale_y * 0.5f + transform->translation.j;
	matrix.up.k = transform->scale.k;
	matrix.position.z = transform->translation.k;

	switch (destination_mask)
	{
	case _shader_component_mask_x_uniform_scale:
	case _shader_component_mask_y_uniform_scale:
	case _shader_component_mask_z_uniform_scale:
	case _shader_component_mask_w_uniform_scale:
		constant->n[destination_mask - _shader_component_mask_x_uniform_scale] = matrix.forward.i;
		break;
	case _shader_component_mask_xy_2d_scale:
		constant->i = matrix.forward.i;
		constant->j = matrix.left.j;
		break;
	case _shader_component_mask_zw_2d_scale:
		constant->k = matrix.forward.i;
		constant->l = matrix.left.j;
		break;
	case _shader_component_mask_xy_2d_translation:
		constant->i = matrix.position.x;
		constant->j = matrix.position.y;
		break;
	case _shader_component_mask_zw_2d_translation:
		constant->k = matrix.position.x;
		constant->l = matrix.position.y;
		break;
	case _shader_component_mask_xyzw_2d_simple_transform:
		constant->i = matrix.forward.i;
		constant->j = matrix.left.j;
		constant->k = matrix.position.x;
		constant->l = matrix.position.y;
		break;
	case _shader_component_mask_xyw_row1_2d_affine_transform:
		constant->i = matrix.forward.i;
		constant->j = matrix.left.i;
		constant->k = 0.0f;
		constant->l = matrix.position.x;
		break;
	case _shader_component_mask_xyw_row2_2d_affine_transform:
		constant->i = matrix.forward.j;
		constant->j = matrix.left.j;
		constant->k = 0.0f;
		constant->l = matrix.position.y;
		break;
	case _shader_component_mask_xyz_3d_scale:
		constant->i = matrix.forward.i;
		constant->j = matrix.left.j;
		constant->k = matrix.up.k;
		break;
	case _shader_component_mask_xyz_3d_translation:
		constant->i = matrix.position.x;
		constant->j = matrix.position.y;
		constant->k = matrix.position.z;
		break;
	case _shader_component_mask_xyzw_row1_3d_affine_transform:
		constant->i = matrix.forward.i;
		constant->j = matrix.left.i;
		constant->k = matrix.up.i;
		constant->l = matrix.position.x;
		break;
	case _shader_component_mask_xyzw_row2_3d_affine_transform:
		constant->i = matrix.forward.j;
		constant->j = matrix.left.j;
		constant->k = matrix.up.j;
		constant->l = matrix.position.y;
		break;
	case _shader_component_mask_xyzw_row3_3d_affine_transform:
		constant->i = matrix.forward.k;
		constant->j = matrix.left.k;
		constant->k = matrix.up.k;
		constant->l = matrix.position.z;
		break;
	default:
		match_unreachable(THIS_FILE, 3980);
	}

	return true;
}

#ifdef OPENH2_NATIVE
/* port: check every selected fragment before assembling the pixel shader. */
static void check_pixel_shader(s_shader_pass_postprocess_definition_new const *pass, s_tag_block_index const &fragments,
	long const *switch_externs, long switch_count, long fragment_limit)
{
	if (fragments.count > fragment_limit || !cache_file_tag_block_valid<s_pixel_shader_fragment>(pass->ps_fragments) ||
		fragments.start_index + fragments.count > pass->ps_fragments.count ||
		!cache_file_tag_block_valid<s_pixel_shader_permutation_new>(pass->ps_permutations) ||
		!cache_file_tag_block_valid<s_pixel_shader_combiner>(pass->ps_combiners))
		throw std::runtime_error("invalid pixel shader fragments");

	long stage_count = 0;
	for (long i = 0; i < fragments.count; i++)
	{
		s_pixel_shader_fragment const *fragment = pass->get_ps_fragment(fragments.start_index + i);
		long parameter = fragment->switch_parameter_index;
		if (parameter < NONE || parameter >= switch_count)
			throw std::runtime_error("invalid pixel shader switch");

		long selection = parameter == NONE ? 0 : switch_externs[parameter];
		if (selection < 0 || selection >= fragment->permutations.count ||
			fragment->permutations.start_index + fragment->permutations.count > pass->ps_permutations.count)
			throw std::runtime_error("invalid pixel shader permutation");

		s_pixel_shader_permutation_new const *permutation = pass->get_ps_permutation(fragment->permutations.start_index + selection);
		if (parameter != NONE && permutation->enum_index != selection)
			throw std::runtime_error("unexpected pixel shader permutation");
		if (permutation->combiners.count)
		{
			stage_count += permutation->combiners.count;
			if (TEST_FLAG(permutation->flags, _pixel_shader_permutation_has_final_combiner_bit))
				stage_count--;
			if (stage_count > k_final_combiner_index ||
				permutation->combiners.start_index + permutation->combiners.count > pass->ps_combiners.count)
				throw std::runtime_error("invalid pixel shader combiners");
		}
	}
}
#endif

void c_shader_submission_interface_new::build_pixel_shader()
{
	match_assert(THIS_FILE, 3988, m_shader_pass_implementation!=NULL);

#ifdef OPENH2_NATIVE
	/* port: use the actual switch and fragment storage limits. */
	check_pixel_shader(m_shader_pass_definition, m_shader_pass_implementation->ps_fragments,
		m_switch_externs, NUMBEROF(m_switch_externs), NUMBEROF(m_fragment_first_stages));
#endif
	unsigned long combiner_count = 0;
	s_pixel_shader_permutation_new const *permutations = m_shader_pass_definition->get_ps_permutation(0);
	s_pixel_shader_combiner const *combiners = m_shader_pass_definition->get_ps_combiner(0);
	bool has_final_combiner = false;

#ifdef OPENH2_NATIVE
	/* port: read only the shared settings from the packed pass. */
	D3DPIXELSHADERDEF pixel_shader;
	copy_pixel_shader(&pixel_shader, m_shader_pass_implementation);
	m_pixel_shader.PSTextureModes = pixel_shader.PSTextureModes;
	m_pixel_shader.PSInputTexture = pixel_shader.PSInputTexture;
	m_pixel_shader.PSDotMapping = pixel_shader.PSDotMapping;
#else
	m_pixel_shader.PSTextureModes = ((D3DPIXELSHADERDEF const *)m_shader_pass_implementation->pixel_shader)->PSTextureModes;
	m_pixel_shader.PSInputTexture = ((D3DPIXELSHADERDEF const *)m_shader_pass_implementation->pixel_shader)->PSInputTexture;
	m_pixel_shader.PSDotMapping = ((D3DPIXELSHADERDEF const *)m_shader_pass_implementation->pixel_shader)->PSDotMapping;
#endif

	for (long fragment_index = 0; fragment_index < m_shader_pass_implementation->ps_fragments.count; fragment_index++)
	{
		s_pixel_shader_fragment const *fragment = m_shader_pass_definition->get_ps_fragment(m_shader_pass_implementation->ps_fragments.start_index + fragment_index);
		s_pixel_shader_permutation_new const *current_permutation = NULL;
		s_pixel_shader_combiner const *combiner = NULL;

		m_fragment_first_stages[fragment_index] = (char)combiner_count;

		if (fragment->switch_parameter_index == NONE)
		{
			current_permutation = permutations + fragment->permutations.start_index;
		}
		else
		{
			match_assert(THIS_FILE, 4015, m_switch_externs[fragment->switch_parameter_index]<fragment->permutations.count);
			current_permutation = permutations + fragment->permutations.start_index + m_switch_externs[fragment->switch_parameter_index];
			match_assert(THIS_FILE, 4018, current_permutation->enum_index==m_switch_externs[fragment->switch_parameter_index]);
		}

#ifdef OPENH2_NATIVE
		/* port: empty alternatives have no combiner address. */
		if (!current_permutation->combiners.count)
			continue;
#endif
		combiner = combiners + current_permutation->combiners.start_index;

		for (long combiner_index = 0; combiner_index < current_permutation->combiners.count; combiner_index++)
		{
			if (!TEST_FLAG(current_permutation->flags, _pixel_shader_permutation_has_final_combiner_bit) || combiner_index + 1 != current_permutation->combiners.count)
			{
				m_pixel_shader.PSRGBInputs[combiner_count] = combiner->rgb_inputs;
				m_pixel_shader.PSRGBOutputs[combiner_count] = combiner->rgb_outputs;
				m_pixel_shader.PSAlphaInputs[combiner_count] = combiner->alpha_inputs;
				m_pixel_shader.PSAlphaOutputs[combiner_count] = combiner->alpha_outputs;
				m_pixel_shader.PSConstant0[combiner_count] = combiner->constant0;
				m_pixel_shader.PSConstant1[combiner_count] = combiner->constant1;
				combiner_count++;
			}
			else
			{
				m_pixel_shader.PSFinalCombinerInputsABCD = combiner->rgb_inputs;
				m_pixel_shader.PSFinalCombinerInputsEFG = combiner->alpha_inputs;
				m_pixel_shader.PSFinalCombinerConstant0 = combiner->constant0;
				m_pixel_shader.PSFinalCombinerConstant1 = combiner->constant1;
				has_final_combiner = true;
				break;
			}

			combiner++;
		}
	}

	if (!has_final_combiner)
	{
		m_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		m_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_ZERO);
	}

	m_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(FLOOR(combiner_count, 1), PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
}

real c_shader_submission_interface_new::calculate_desired_mipmap_lod(real log_bitmap_dimension)
{
	real mipmap_lod = 0.0f;

	if (!render.force_highest_level_of_detail)
	{
		mipmap_lod = log_bitmap_dimension + m_log_mipmap_scale - k_mipmap_lod_bias;
		mipmap_lod = PIN(mipmap_lod, 0.0f, k_maximum_desired_mipmap_lod);
	}

	return mipmap_lod;
}

void rasterizer_shader_submit_initialize(void)
{
	shader_submit_initialize_pending = true;
	g_shader_submit_interface.reset();
}

void rasterizer_shader_submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels)
{
	profile_enter(rasterizer_shader_submit_profile);

	if (shader_submit_initialize_pending)
	{
		profile_enter(rasterizer_shader_submit_initialize_profile);
		g_shader_submit_interface.reset();
		D3DDevice::SetRenderState(D3DRS_LOGICOP, D3DLOGICOP_NONE);
		D3DDevice::SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
		D3DDevice::SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		D3DDevice::SetRenderState(D3DRS_ZBIAS, 0);
		D3DDevice::SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		D3DDevice::SetRenderState(D3DRS_SAMPLEALPHA, 0);
		D3DDevice::SetRenderState(D3DRS_ALPHAREF, 0);
		D3DDevice::SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
		D3DDevice::SetRenderState(D3DRS_FRONTFACE, D3DFRONT_CW);
		D3DDevice::SetTextureStageState(0, D3DTSS_COLORSIGN, 0);
		D3DDevice::SetTextureStageState(1, D3DTSS_COLORSIGN, 0);
		D3DDevice::SetTextureStageState(2, D3DTSS_COLORSIGN, 0);
		D3DDevice::SetTextureStageState(3, D3DTSS_COLORSIGN, 0);
		rasterizer_submit_texture(0, NULL);
		rasterizer_submit_texture(1, NULL);
		rasterizer_submit_texture(2, NULL);
		rasterizer_submit_texture(3, NULL);
		shader_submit_initialize_pending = false;
		profile_exit(rasterizer_shader_submit_initialize_profile);
	}

	if (shader_index != NONE && tag_get_group_tag(shader_index) == SHADER_DEFINITION_TAG)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		global_rasterizer_state.shader_specular_type = shader->specular_type;
		global_rasterizer_state.shader_lightmap_type = shader->lightmap_type;
		global_rasterizer_state.shader_lightmap_specular_brightness = shader->lightmap_specular_brightness;
		global_rasterizer_state.shader_lightmap_ambient_bias = shader->lightmap_ambient_bias;
	}
	else
	{
		global_rasterizer_state.shader_specular_type = 0;
		global_rasterizer_state.shader_lightmap_type = 0;
		global_rasterizer_state.shader_lightmap_specular_brightness = 0.0f;
		global_rasterizer_state.shader_lightmap_ambient_bias = 0.0f;
	}

#ifdef OPENH2_NATIVE
	/* port: a rejected submission must not be reused as the current shader on retry. */
	try
	{
		g_shader_submit_interface.submit(shader_index, level_of_detail, layer_index, pass_index, implementation_index, lod_screen_pixels);
	}
	catch (...)
	{
		g_shader_submit_interface.reset();
		shader_submit_initialize_pending = true;
		profile_exit(rasterizer_shader_submit_profile);
		throw;
	}
#else
	g_shader_submit_interface.submit(shader_index, level_of_detail, layer_index, pass_index, implementation_index, lod_screen_pixels);
#endif

	if (stencilshadow_control.shader_profile_mode != _shader_profile_mode_none)
	{
		rasterizer_shader_submit_profile_mode(stencilshadow_control.shader_profile_mode, shader_index, level_of_detail, layer_index, pass_index, implementation_index, lod_screen_pixels);
	}

	profile_exit(rasterizer_shader_submit_profile);
}

void rasterizer_shader_signal_new_extern_info(shader_extern_info const *info)
{
	if (global_rasterizer_state.extern_info != info || info == NULL)
	{
		global_rasterizer_state.extern_info = info;
		g_shader_submit_interface.signal_object_has_changed();
		g_shader_submit_interface.signal_object_lighting_has_changed();
	}
}

void rasterizer_shader_signal_new_extern_shader(long extern_shader_index)
{
	g_shader_submit_interface.signal_extern_shader_has_changed(extern_shader_index);
}

void rasterizer_shader_signal_new_view(void)
{
	g_shader_submit_interface.signal_view_has_changed();
}

void rasterizer_shader_signal_new_light(void)
{
	g_shader_submit_interface.signal_light_has_changed();
}

void rasterizer_xbox_setup_window_level_of_detail_constants(void)
{
	for (long i = 0; i < k_shader_level_of_detail_bias_count; i++)
	{
		window_level_of_detail_scales[i] = 1.0f / (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) * shader_level_of_detail_bias_scales[i];
	}

	window_level_of_detail_scales[_shader_level_of_detail_bias_cinematic] = window_level_of_detail_scales[_shader_level_of_detail_bias_none];
	if (cinematic_in_progress())
	{
		window_level_of_detail_scales[_shader_level_of_detail_bias_cinematic] *= 2.0f;
	}
}

bool rasterizer_get_shader_level_of_detail(long shader_index, real screen_pixels, long shader_level_of_detail_bias, long *level_of_detail)
{
	long i = 0;
	long level_of_detail_count = shader_get_level_of_detail_count(shader_index);

	match_vassert(THIS_FILE, 4327,
		shader_level_of_detail_bias >= 0 && shader_level_of_detail_bias < k_shader_level_of_detail_bias_count_with_cinematic,
		"shader_level_of_detail_bias>=0 && shader_level_of_detail_bias<k_shader_level_of_detail_bias_count");

	if (render.force_highest_level_of_detail)
	{
		screen_pixels *= 2.0f;
	}

	if (shader_level_of_detail_bias != _shader_level_of_detail_bias_never)
	{
		real projected_height_percentage = screen_pixels * window_level_of_detail_scales[shader_level_of_detail_bias];

		for (i = 0; i < level_of_detail_count; i++)
		{
			s_shader_template_postprocess_level_of_detail_new const *definition = shader_get_level_of_detail(shader_index, i);

			if (projected_height_percentage >= definition->projected_height_percentage)
			{
				break;
			}
		}
	}

	*level_of_detail = i;
	*level_of_detail = PIN(*level_of_detail, 0, level_of_detail_count - 1);

	return *level_of_detail < level_of_detail_count;
}

static void rasterizer_shader_submit_profile_mode(long profile_mode, long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, long lod_screen_pixels)
{
	D3DPIXELSHADERDEF pixel_shader;

	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));

	switch (profile_mode)
	{
	case _shader_profile_mode_level_of_detail:
		pixel_shader.PSConstant0[0] = level_of_detail_colors[level_of_detail];
		break;
	case _shader_profile_mode_pass_count:
	{
		long pass_count = 0;

		for (long i = 0; i < k_number_of_render_layers; i++)
		{
			if (i != _render_layer_lightaccum_diffuse
				&& i != _render_layer_lightaccum_specular
				&& i != _render_layer_lightaccum_albedo
				&& i != _render_layer_shadow_buffer_generate
				&& i != _render_layer_shadow_buffer_apply
				&& i != _render_layer_fog)
			{
				pass_count += shader_get_pass_count(shader_index, level_of_detail, i);
			}
		}

		pixel_shader.PSConstant0[0] = pass_count_colors[PIN(pass_count, 0, NUMBEROF(pass_count_colors) - 1)];
		break;
	}
	case _shader_profile_mode_instruction_count:
	{
		long instructions = 0;

		for (long i = 0; i < k_number_of_render_layers; i++)
		{
			if (i != _render_layer_lightaccum_diffuse
				&& i != _render_layer_lightaccum_specular
				&& i != _render_layer_lightaccum_albedo
				&& i != _render_layer_shadow_buffer_generate
				&& i != _render_layer_shadow_buffer_apply
				&& i != _render_layer_fog)
			{
				/* Nothing counts the instructions of a shader. */
				instructions += 0;
			}
		}

		instructions = PIN(instructions, 0, 16);
		long red = PIN((instructions - 8) * 32, 0, 255);
		long green = instructions < 8 ? PIN(instructions * 32, 0, 255) : PIN((16 - instructions) * 32, 0, 255);
		long blue = PIN((8 - instructions) * 32, 0, 255);

		pixel_shader.PSConstant0[0] = 0xFF000000 | (red << 16) | (green << 8) | blue;
		break;
	}
	case _shader_profile_mode_overdraw:
	case _shader_profile_mode_overdraw_z:
	case _shader_profile_mode_layers_overdraw:
	case _shader_profile_mode_layers_overdraw_z:
		pixel_shader.PSConstant0[0] = 0xFF202020;

		if (profile_mode == _shader_profile_mode_overdraw || profile_mode == _shader_profile_mode_layers_overdraw)
		{
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		}

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	default:
		pixel_shader.PSConstant0[0] = 0xFFFF0000;
		stencilshadow_control.shader_profile_layer = PIN(stencilshadow_control.shader_profile_layer, 0, k_number_of_render_layers - 1);

		if (shader_get_pass_count(shader_index, level_of_detail, stencilshadow_control.shader_profile_layer) > 0)
		{
			pixel_shader.PSConstant0[0] = 0xFF00FF00;
		}
		break;
	}

	pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.PSFinalCombinerConstant0 = pixel_shader.PSConstant0[0];
	pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
	pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_ZERO);
	D3DDevice::SetPixelShaderProgram(&pixel_shader);
}

void rasterizer_shader_submit_prepare_offscreen_textures(long shader_index, long layer_index)
{
	if (shader_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		if (shader->shader_template.index != NONE)
		{
			s_shader_template const *shader_template = (s_shader_template const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
			bool target_changed = false;

			if (TEST_FLAG(shader_template->flags, _shader_template_force_active_camo_bit) && layer_index == _render_layer_transparent)
			{
				rasterizer_fullscreen_quad_copy_backbuffer_to_target(NONE, true);
				target_changed = true;
			}

			if (shader_template->auxiliary1_shader.index != NONE && shader_postprocess_layer_to_render_layer(shader_template->auxiliary1_layer) == layer_index)
			{
				rasterizer_shader_submit_and_render_to_target(shader_template->auxiliary1_shader.index, layer_index, NONE, 0, _rasterizer_target_auxiliary1, true);
				target_changed = true;
			}

			if (shader_template->auxiliary2_shader.index != NONE && shader_postprocess_layer_to_render_layer(shader_template->auxiliary2_layer) == layer_index)
			{
				rasterizer_shader_submit_and_render_to_target(shader_template->auxiliary2_shader.index, layer_index, NONE, 0, _rasterizer_target_sun_glow_secondary, true);
				target_changed = true;
			}

			if (target_changed)
			{
				if (global_rasterizer_state.layer_target != NONE)
				{
					rasterizer_set_target((short)global_rasterizer_state.layer_target, 0, true);
				}
				else
				{
					rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				}

				rasterizer_shader_submit_initialize();
			}
		}
	}
}
