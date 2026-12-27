/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "effects/light_volume_definitions.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\rasterizer_light_volume_definitions.cpp"

enum
{
	k_maximum_sprites_per_light_volume = 256,
	k_maximum_volumes_per_light_volume_definition = 16
};

static real const k_minimum_radius_fraction = 0.00390625f; /* the name is a guess */

/* the bit of s_light_volume.runtime_flags behind _light_volume_runtime_linear_offsets_bit */
enum
{
	_light_volume_runtime_out_of_memory_bit = 2
};

/* ---------- types */

struct s_light_volume_x_element
{
	real x;
	real r;
	real r_sum;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static void light_volume_definition_construct(void *element);
static void light_volume_construct(void *element);
static void light_volume_aspect_construct(void *element);
#endif // TAG_BUILD

bool light_volume_postprocess(long tag_index, void *element, bool for_editing);

#ifdef TAG_BUILD
/* ---------- globals */

extern tag_reference_definition global_bitmap_reference;
extern tag_struct_definition scalar_function_struct;
extern tag_struct_definition color_function_struct;

/* ---------- tag definitions */

TAG_FLAGS(light_volume_volume_flags, 6)
{
	"force linear radius function",
	"force linear offset",
	"force differential evaluation",
	"fuzzy",
	"not scaled by event duration",
	"scaled by marker"
};

TAG_BLOCK_CONSTRUCTED(static, light_volume_aspect_block, "aspect", 1, sizeof(s_light_volume_aspect), NULL, NULL, light_volume_aspect_construct, NULL)
{
	FIELD_EXPLANATION("SCALE FACTORS", "These function control the screenspace aspect ratio of each sprite relative to the projected forward axis. Note that there is no range-input to these functions, because it would not make sense to stretch sprites when the light volume is facing directly towards or away from the camera (which way would we stretch them?)"),
	FIELD_EXPLANATION("ALONG-AXIS SCALE", "Values higher than 1 along the axis will cause sprites to elongate and overlap more regardless of the orientation of the light volume, whereas values lower than 1 will cause sprite separation."),
	{ _field_struct, "along axis", &scalar_function_struct },
	FIELD_EXPLANATION("AWAY-FROM-AXIS SCALE", "Values higher than 1 away from the axis will cause the light volume to appear thicker."),
	{ _field_struct, "away from axis", &scalar_function_struct },
	FIELD_EXPLANATION("PARALLEL SCALE", 
		"When the light volume is viewed directly towards (parallel) or away from the camera, the scale factors above are interpolated towards this constant value. The threshold angle controls when the light volume is considered to be 100% parallel for these computations. The exponent controls how quickly the transition from using the perpendicular scale factors to using the parallel scale factor happens, e.g.:\n"
		"\n"
		"* exponent=0.0 -> perpendicular scale factors will always be used unless below threshold angle\n"
		"* exponent=0.1 -> transition quickly as viewing angle becomes perpendicular\n"
		"* exponent=1.0 -> transition smoothly between perpendicular and parallel\n"
		"* exponent=9.0 -> transition quickly as viewing angle becomes parallel"),
	{ _field_real, "parallel scale" },
	{ _field_angle, "parallel threshold angle:degrees" },
	{ _field_real, "parallel exponent" },
	FIELD_TERMINATOR
};

TAG_BLOCK(light_volume_runtime_offset_block, k_maximum_sprites_per_light_volume, sizeof(real_vector2d), NULL, NULL, NULL)
{
	{ _field_real_vector2d, "" },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, light_volume_volume_block, "volume", k_maximum_volumes_per_light_volume_definition, sizeof(s_light_volume), light_volume_postprocess, NULL, light_volume_construct, NULL)
{
	FIELD_EXPLANATION("VOLUME", 
		"If no bitmap is selected, the default glow bitmap will be used. Sprite count controls how many sprites are used to render this volume. Using more sprites will result in a smoother and brighter effect, at a slight performance penalty. Don't touch the flags unless you know what you're doing (they should be off by default).\n"
		"\n"
		"Be careful with the 'fuzzy' flag! It should be used on very wide light volumes to make them blend smoothly into solid geometry rather than \"cutting\" into the zbuffer. Using this feature will make light volumes several times slower when they fill a large portion of the screen."),
	{ _field_long_flags, "flags", &light_volume_volume_flags },
	FIELD_USELESS_PAD(16),
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_long_integer, "sprite count:[4,256]" },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("OFFSET", 
		"This function controls the offset along the projected forward axis of the light volume. The output range of this function is the distance in WORLD UNITS from the origin where the first and last sprite are rendered. The input to this function is the fractional value (from 0 to 1) along the projected axis. Using a transition function such as \"late\" will result in more sprites being bunched up towards the origin and spaced further apart near the end.\n"
		"\n"
		"Note that this and other functions in this tag have a range-input, which is controlled by the output of the FACING function below."),
	{ _field_struct, "offset function", &scalar_function_struct },
	FIELD_EXPLANATION("RADIUS", "This function controls the radius in WORLD UNITS of each sprite along the projected forward axis. Using a smaller min value and a larger max value results in a light volume that looks like a cone."),
	{ _field_struct, "radius function", &scalar_function_struct },
	FIELD_EXPLANATION("BRIGHTNESS", "This function controls the overall brightness (in [0,1]) of each sprite along the projected forward axis. Note that since the sprites are additive, they will be brighter in areas where they overlap more even if this function is constant, so it may be useful to use the brightness function to compensate for this."),
	{ _field_struct, "brightness function", &scalar_function_struct },
	FIELD_EXPLANATION("COLOR", "This function controls the color of each sprite along the projected forward axis. Color is multiplied by brightness to produce the final color that will be applied to the sprite."),
	{ _field_struct, "color function", &color_function_struct },
	FIELD_USELESS_PAD(64),
	FIELD_EXPLANATION("FACING", 
		"The input to this function is the facing angle between the light volume and the camera. Zero represents facing towards (parallel) or away from the camera and 1.0 represents facing perpendicular to the camera.\n"
		"\n"
		"The output of this function is fed into the range-input of the functions above."),
	{ _field_struct, "facing function", &scalar_function_struct },
	FIELD_USELESS_PAD(64),
	{ _field_block, "aspect", &light_volume_aspect_block },
	FIELD_USELESS_PAD(64),
	FIELD_EXPLANATION("POSTPROCESS CONTROL", "ADVANCED STUFF!! Don't change these values!!"),
	{ _field_real_fraction, "radius frac min*:[0.00390625, 1.0]" },
	{ _field_real_fraction, "DEPRECATED!! x-step exponent*:[0.5, 0.875]" },
	{ _field_long_integer, "DEPRECATED!! x-buffer length*:[32, 512]" },
	{ _field_long_integer, "x-buffer spacing*:[1, 256]" },
	{ _field_long_integer, "x-buffer min iterations*:[1, 256]" },
	{ _field_long_integer, "x-buffer max iterations*:[1, 256]" },
	{ _field_real_fraction, "x-delta max error*:[0.001, 0.1]" },
	FIELD_USELESS_PAD(48),
	FIELD_SKIP(4),
	{ _field_block, "*", &light_volume_runtime_offset_block },
	FIELD_SKIP(48),
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, light_volume_block, "light_volume", 1, sizeof(s_light_volume_definition), NULL, NULL, light_volume_definition_construct, NULL)
{
	FIELD_EXPLANATION("LIGHT VOLUME", "Light volumes are rendered as a sequence of glowy sprites, just like in Metal Gear Solid 2. Each instance of the light volume is rendered separately; this allows, for example, a narrow bright white volume to be overlaid on top of a fuzzy wide colored volume, or anything else you want!"),
	FIELD_USELESS_PAD(64),
	{ _field_real, "falloff distance from camera:world units" },
	{ _field_real, "cutoff distance from camera:world units" },
	FIELD_USELESS_PAD(32),
	{ _field_block, "volumes", &light_volume_volume_block },
	FIELD_TERMINATOR
};

TAG_GROUP_WITH_BLOCK(light_volume, LIGHT_VOLUME_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, light_volume_block);
#endif // TAG_BUILD

/* ---------- code */

bool light_volume_postprocess(long tag_index, void *element, bool for_editing)
{
	if (!for_editing)
	{
		s_light_volume *volume = (s_light_volume *)element;

		volume->sprite_count = PIN(volume->sprite_count, 4, 256);
		volume->radius_fraction_minimum = PIN(volume->radius_fraction_minimum, k_minimum_radius_fraction, 1.0f);
		volume->x_step_exponent = PIN(volume->x_step_exponent, 0.5f, 0.875f);
		volume->x_buffer_length = PIN(volume->x_buffer_length, 32, 512);
		volume->x_buffer_spacing = PIN(volume->x_buffer_spacing, 1, 256);
		volume->x_buffer_min_iterations = PIN(volume->x_buffer_min_iterations, 1, 256);
		volume->x_buffer_max_iterations = PIN(volume->x_buffer_max_iterations, volume->x_buffer_min_iterations, 256);
		volume->x_delta_maximum_error = PIN(volume->x_delta_maximum_error, 0.001f, 0.1f);

		tag_block_resize(&volume->runtime_offsets, 0);
		csmemset(volume->runtime_offset_results, 0, sizeof(volume->runtime_offset_results));

		if (TEST_BIT(volume->flags, _light_volume_force_differential_evaluation_bit))
		{
			SET_FLAG(volume->flags, _light_volume_force_linear_offsets_bit, false);
			SET_FLAG(volume->flags, _light_volume_force_linear_radius_function_bit, false);
		}
		else if (TEST_BIT(volume->flags, _light_volume_force_linear_offsets_bit) ||
			volume->radius_function.get_function_type() == c_function_definition::_function_type_constant ||
			volume->radius_function.get_clamp_range_min() < 0.0f ||
			volume->radius_function.get_clamp_range_max() < 0.0f ||
			volume->radius_function.get_clamp_range_min() == volume->radius_function.get_clamp_range_max() ||
			volume->radius_fraction_minimum == 1.0f ||
			volume->sprite_count == 0)
		{
			SET_FLAG(volume->runtime_flags, _light_volume_runtime_linear_offsets_bit, true);
		}
		else if (TEST_BIT(volume->flags, _light_volume_force_linear_radius_function_bit) ||
			volume->radius_function.get_function_type() == c_function_definition::_function_type_identity ||
			volume->radius_function.get_function_type() == c_function_definition::_function_type_linear)
		{
			SET_FLAG(volume->runtime_flags, _light_volume_runtime_exponential_radius_bit, true);
		}

		if (!TEST_BIT(volume->flags, _light_volume_force_linear_offsets_bit) && !TEST_BIT(volume->flags, _light_volume_force_linear_radius_function_bit))
		{
			if (tag_block_resize(&volume->runtime_offsets, volume->sprite_count))
			{
				long buffer_length = volume->sprite_count * volume->x_buffer_spacing - volume->x_buffer_spacing + 1;
				s_light_volume_x_element *x_buffer = (s_light_volume_x_element *)match_malloc(THIS_FILE, 129, buffer_length * sizeof(s_light_volume_x_element));

				if (x_buffer)
				{
					s_light_volume_runtime_offset *runtime_offsets = TAG_BLOCK_GET_ELEMENT(&volume->runtime_offsets, 0, s_light_volume_runtime_offset);
					long function_index;
					real radius_minimum = volume->radius_function.get_clamp_range_min();
					real radius_maximum = volume->radius_function.get_clamp_range_max();
					real radius_scale = 1.0f;

					if (radius_minimum > 0.0f || radius_maximum > 0.0f)
					{
						radius_scale = 1.0f / MAX(radius_minimum, radius_maximum);
					}

					csmemset(runtime_offsets, 0, volume->sprite_count * sizeof(s_light_volume_runtime_offset));

					for (function_index = 0; function_index < k_light_volume_offset_function_count; function_index++)
					{
						real maximum_delta = 0.0f;
						real maximum_error = 0.0f;

						csmemset(x_buffer, 0, buffer_length * sizeof(s_light_volume_x_element));

						for (long iteration = 0; iteration < volume->x_buffer_max_iterations; iteration++)
						{
							long index;

							volume->runtime_offset_results[function_index].iterations++;
							match_assert(THIS_FILE, 163, volume->runtime_offset_results[function_index].iterations<=volume->x_buffer_max_iterations);

							for (index = 0; index < buffer_length; index++)
							{
								s_light_volume_x_element *x_element = &x_buffer[index];

								if (iteration == 0)
								{
									x_element->x = (real)index / (real)(buffer_length - 1);
								}
								else
								{
									match_assert(THIS_FILE, 176, x_element->r>0.0f);
									match_assert(THIS_FILE, 177, x_buffer[buffer_length - 1].r_sum>0.0f);

									real x = x_element->r_sum / x_buffer[buffer_length - 1].r_sum;
									real delta = fabsf(x - x_element->x);

									x_element->x = x;
									maximum_delta = MAX(maximum_delta, delta);
									maximum_error = MAX(maximum_error, delta / x_element->r);

									if (index == buffer_length - 1 &&
										(iteration + 1 == volume->x_buffer_max_iterations ||
										(iteration + 1 >= volume->x_buffer_min_iterations && maximum_error <= volume->x_delta_maximum_error)))
									{
										for (index = 0; index < volume->sprite_count; index++)
										{
											((real *)&runtime_offsets[index])[function_index] = x_buffer[index * volume->x_buffer_spacing].x;
										}

										volume->runtime_offset_results[function_index].maximum_error = maximum_error;
										volume->runtime_offset_results[function_index].maximum_delta = maximum_delta;
										break;
									}
								}
							}

							for (index = 0; index < buffer_length; index++)
							{
								s_light_volume_x_element *x_element = &x_buffer[index];
								real r = volume->radius_function.evaluate_and_map_to_output_range(x_element->x, (real)function_index);

								x_element->r = PIN(radius_scale * r, volume->radius_fraction_minimum, 1.0f);
								x_element->r_sum = x_element->r + (index > 0 ? x_buffer[index - 1].r_sum : 0.0f);
							}
						}

						match_vassert(THIS_FILE, 220, IN_RANGE(volume->runtime_offset_results[function_index].iterations, volume->x_buffer_min_iterations, volume->x_buffer_max_iterations),
							"IN_RANGE( volume->runtime_offset_results[function_index].iterations, volume->x_buffer_min_iterations, volume->x_buffer_max_iterations)");
					}

					match_free(THIS_FILE, 223, x_buffer);
					x_buffer = NULL;
				}
				else
				{
					SET_FLAG(volume->runtime_flags, _light_volume_runtime_linear_offsets_bit, true);
					SET_FLAG(volume->runtime_flags, _light_volume_runtime_out_of_memory_bit, true);
				}
			}
			else
			{
				SET_FLAG(volume->runtime_flags, _light_volume_runtime_linear_offsets_bit, true);
				SET_FLAG(volume->runtime_flags, _light_volume_runtime_out_of_memory_bit, true);
			}
		}
	}

	return true;
}

#ifdef TAG_BUILD
static void light_volume_definition_construct(void *element)
{
	s_light_volume_definition *definition = (s_light_volume_definition *)element;

	definition->falloff_distance_from_camera = 90.0f;
	definition->cutoff_distance_from_camera = 100.0f;
}

static void light_volume_construct(void *element)
{
	s_light_volume *volume = (s_light_volume *)element;

	volume->sprite_count = 32;

	volume->offset_function.set_ranged(true);
	volume->offset_function.set_function_type(c_function_definition::_function_type_identity);
	volume->offset_function.set_clamp_range_min(0.0f);
	volume->offset_function.set_clamp_range_max(1.0f);

	volume->radius_function.set_ranged(true);
	volume->radius_function.set_function_type(c_function_definition::_function_type_identity);
	volume->radius_function.set_clamp_range_min(0.01f);
	volume->radius_function.set_clamp_range_max(0.1f);

	volume->brightness_function.set_ranged(true);
	volume->brightness_function.set_function_type(c_function_definition::_function_type_constant);
	volume->brightness_function.set_constant(0, 1.0f);
	volume->brightness_function.set_constant(1, 1.0f);

	volume->color_function.set_ranged(true);
	volume->color_function.set_function_type(c_function_definition::_function_type_identity);
	volume->color_function.set_color_graph_type(c_function_definition::_function_color_graph_type_two_color);
	volume->color_function.set_color(0, 0x00FFFFFF);
	volume->color_function.set_color(1, 0x00FF0000);

	volume->facing_function.set_ranged(false);
	volume->facing_function.set_function_type(c_function_definition::_function_type_identity);
	volume->facing_function.set_clamp_range_min(0.0f);
	volume->facing_function.set_clamp_range_max(1.0f);

	volume->radius_fraction_minimum = 0.03125f;
	volume->x_step_exponent = 0.5f;
	volume->x_buffer_length = 512;
	volume->x_buffer_spacing = 32;
	volume->x_buffer_min_iterations = 4;
	volume->x_buffer_max_iterations = 32;
	volume->x_delta_maximum_error = 0.01f;
}

static void light_volume_aspect_construct(void *element)
{
	s_light_volume_aspect *aspect = (s_light_volume_aspect *)element;

	aspect->along_axis.set_ranged(false);
	aspect->along_axis.set_function_type(c_function_definition::_function_type_constant);
	aspect->along_axis.set_constant(0, 6.0f);
	aspect->along_axis.set_constant(1, 6.0f);

	aspect->away_from_axis.set_ranged(false);
	aspect->away_from_axis.set_function_type(c_function_definition::_function_type_constant);
	aspect->away_from_axis.set_constant(0, 1.0f);
	aspect->away_from_axis.set_constant(1, 1.0f);

	aspect->parallel_scale = 1.0f;
	aspect->parallel_threshold_angle = 1.75f * k_degrees_to_radians;
	aspect->parallel_exponent = 0.75f;
}
#endif // TAG_BUILD
