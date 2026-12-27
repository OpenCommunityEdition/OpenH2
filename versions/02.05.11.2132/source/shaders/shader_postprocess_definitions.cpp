/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "math/real_math.h"
#include "render/render_layers.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_BLOCK(shader_postprocess_overlay_block, k_maximum_overlays_per_shader_postprocess_implementation, sizeof(s_shader_postprocess_overlay), NULL, NULL, NULL)
{
	{ _field_char_integer, "source parameter index" },
	{ _field_char_integer, "source override*" },
	{ _field_char_integer, "component mask*" },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_vs_constant_block, k_maximum_vs_registers_per_shader_postprocess_implementation, sizeof(s_shader_postprocess_vs_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "register bank*" },
	{ _field_char_integer, "register index*" },
	{ _field_char_integer, "pass constant data index*" },
	FIELD_PAD(1),
	{ _field_real, "x*" },
	{ _field_real, "y*" },
	{ _field_real, "z*" },
	{ _field_real, "w*" },
	{ _field_block, "overlays*", &shader_postprocess_overlay_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_ps_constant_block, k_maximum_ps_registers_per_shader_postprocess_implementation, sizeof(s_shader_postprocess_ps_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "register bank*" },
	{ _field_char_integer, "register index*" },
	{ _field_char_integer, "pass constant index*" },
	FIELD_PAD(1),
	{ _field_argb_color, "data*" },
	{ _field_block, "overlays*", &shader_postprocess_overlay_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_state_block, k_maximum_states_per_shader_postprocess_implementation, sizeof(s_shader_postprocess_state), NULL, NULL, NULL)
{
	{ _field_char_integer, "source parameter index*" },
	{ _field_char_integer, "source override*" },
	{ _field_char_integer, "pass state index*" },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_texture_block, k_maximum_textures_per_shader_pass_implementation, sizeof(s_shader_postprocess_texture), NULL, NULL, NULL)
{
	{ _field_tag_reference, "source bitmap*", &global_bitmap_reference },
	{ _field_short_integer, "source bitmap index*" },
	{ _field_short_integer, "source override*" },
	{ _field_short_integer, "pass parameter flags" },
	FIELD_PAD(2),
	{ _field_block, "states*", &shader_postprocess_state_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_implementation_block, k_maximum_implementations_per_shader_pass, sizeof(s_shader_postprocess_implementation), NULL, NULL, NULL)
{
	{ _field_block, "VS constants*", &shader_postprocess_vs_constant_block },
	{ _field_block, "PS constants*", &shader_postprocess_ps_constant_block },
	{ _field_block, "textures*", &shader_postprocess_texture_block },
	{ _field_block, "states*", &shader_postprocess_state_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_pass_block, k_maximum_passes_per_shader_layer, sizeof(s_shader_postprocess_pass), NULL, NULL, NULL)
{
	{ _field_tag_reference, "pass*", &global_shader_pass_reference },
	{ _field_block, "implementations*", &shader_postprocess_implementation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_postprocess_layer_block, k_number_of_render_layers, sizeof(s_shader_postprocess_layer), NULL, NULL, NULL)
{
	{ _field_block, "passes*", &shader_postprocess_pass_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_shader_postprocess_global_lighting_block, k_shader_global_lighting_model_count, sizeof(s_shader_postprocess_global_lighting_model), NULL, NULL, NULL)
{
	{ _field_enum, "lighting model", &shader_template_global_lighting_model_enum },
	FIELD_PAD(6),
	FIELD_PAD(4),
	{ _field_block, "runtime layers*", &shader_postprocess_layer_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_shader_postprocess_global_lighting_lookup_block, k_shader_global_lighting_model_count, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "lighting model index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_implementation_vs_Vn_constant_block, k_maximum_vs_registers_per_shader_postprocess_implementation, sizeof(s_shader_pass_postprocess_vs_Vn_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "register index*" },
	{ _field_char_integer, "data index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_implementation_vs_Cn_constant_block, k_maximum_vs_registers_per_shader_postprocess_implementation, sizeof(s_shader_pass_postprocess_vs_Cn_constant), NULL, NULL, NULL)
{
	{ _field_char_integer, "first register index*" },
	{ _field_char_integer, "data index*" },
	{ _field_char_integer, "data count*" },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_implementation_vs_constant_data_block, k_maximum_vs_registers_per_shader_postprocess_implementation, sizeof(real_vector4d), NULL, NULL, NULL)
{
	{ _field_real, "x*" },
	{ _field_real, "y*" },
	{ _field_real, "z*" },
	{ _field_real, "w*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shader_pass_postprocess_implementation_state_block, k_maximum_states_per_shader_postprocess_implementation, sizeof(s_shader_pass_postprocess_state), NULL, NULL, NULL)
{
	{ _field_short_integer, "D3D state*" },
	{ _field_short_integer, "texture stage index*" },
	{ _field_long_integer, "data*" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_shader_pass_postprocess_implementation_block, k_maximum_implementations_per_shader_pass, sizeof(s_shader_pass_postprocess_implementation), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_short_integer, "hack pixel shader index*" },
	FIELD_PAD(2),
	FIELD_PAD(240),
	{ _field_block, "VS V[n] constants*", &shader_pass_postprocess_implementation_vs_Vn_constant_block },
	{ _field_block, "VS C[n] constants*", &shader_pass_postprocess_implementation_vs_Cn_constant_block },
	{ _field_block, "VS constant data*", &shader_pass_postprocess_implementation_vs_constant_data_block },
	{ _field_char_integer, "bitmap type 0*" },
	{ _field_char_integer, "bitmap type 1*" },
	{ _field_char_integer, "bitmap type 2*" },
	{ _field_char_integer, "bitmap type 3*" },
	{ _field_short_integer, "texture count*" },
	FIELD_PAD(2),
	{ _field_block, "states*", &shader_pass_postprocess_implementation_state_block },
	FIELD_TERMINATOR
};
