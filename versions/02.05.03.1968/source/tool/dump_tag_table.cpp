/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/dump_tag_table.h"
#include "cseries/cseries_errors.h"
#include "effects/old_particle_definitions.h"
#include "game/game_globals.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "render/render_sprite.h"
#include "shaders/old_shader_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "dump_tag_table.cpp"

enum
{
	SHADER_ENVIRONMENT_TAG = 'senv',
	SHADER_STENCILSHADOW_TAG = 'ssha'
};

/* ---------- macros */

#define VECTOR2D_VALUES(vector) (vector).i, (vector).j
#define RGB_COLOR_VALUES(color) (color).red, (color).green, (color).blue

/* One line of the dump is the row of one tag; without a tag it is the headings of the table. */
#define DUMP_FIELD(name, format, valid, value) \
	if (tag_index == NONE) \
	{ \
		fprintf(file, "%s\t", name); \
	} \
	else if (!(valid)) \
	{ \
		fprintf(file, "\t"); \
	} \
	else \
	{ \
		fprintf(file, format "\t", value); \
	}


/* ---------- types */

typedef void (*dump_tag_proc)(FILE *file, long tag_index);

struct tag_proc_definition
{
	char const *name;
	unsigned long group_tag;
	dump_tag_proc tag_proc;
};

/* ---------- prototypes */

static void dump_environment_shader(FILE *file, long tag_index);
static void dump_stencilshadow_shader(FILE *file, long tag_index);
static void dump_particle_old(FILE *file, long tag_index);

/* ---------- globals */

TAG_FLAGS(shader_environment_flags, NUMBER_OF_SHADER_ENVIRONMENT_FLAGS)
{
	"alpha-tested",
	"bump map is specular mask",
	"true atmospheric fog",
	"no diffuse or specular bloom"
};

TAG_ENUM(shader_environment_type_enum, NUMBER_OF_SHADER_ENVIRONMENT_TYPES)
{
	"normal",
	"blended",
	"blended base specular"
};

TAG_ENUM(shader_environment_detail_function_enum, NUMBER_OF_SHADER_ENVIRONMENT_DETAIL_FUNCTIONS)
{
	"double/biased multiply",
	"multiply",
	"double/biased add"
};

TAG_FLAGS(shader_environment_diffuse_flags, NUMBER_OF_SHADER_ENVIRONMENT_DIFFUSE_FLAGS)
{
	"rescale detail maps",
	"rescale bump map"
};

TAG_ENUM(shader_environment_specular_gloss_enum, NUMBER_OF_SHADER_ENVIRONMENT_SPECULAR_GLOSSES)
{
	"default (normal)",
	"(1) stupidly wide",
	"(2) very very wide",
	"(3) very wide",
	"(4) wide",
	"(5) sorta wide",
	"(6) kinda wide",
	"(8) normal",
	"(9) kinda narrow",
	"(10) narrow",
	"(12) very narrow",
	"(16) stupidly narrow"
};

TAG_ENUM(shader_environment_specular_fresnel_enum, NUMBER_OF_SHADER_ENVIRONMENT_SPECULAR_FRESNELS)
{
	"corrected",
	"uncorrected (linear)"
};

TAG_FLAGS(shader_environment_specular_flags, NUMBER_OF_SHADER_ENVIRONMENT_SPECULAR_FLAGS)
{
	"overbright",
	"extra-shiny",
	"lightmap is specular"
};

TAG_FLAGS(shader_environment_reflection_flags, NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_FLAGS)
{
	"dynamic mirror"
};

TAG_ENUM(shader_environment_reflection_type_enum, NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_TYPES)
{
	"bumped cube-map",
	"flat cube-map",
	"bumped radiosity"
};

TAG_FLAGS(particle_flags, NUMBER_OF_PARTICLE_DEFINITION_FLAGS)
{
	"can animate backwards",
	"animation stops at rest",
	"animation starts on random frame",
	"animate once per frame",
	"dies at rest",
	"dies on contact with structure",
	"tint from diffuse texture",
	"dies on contact with water",
	"dies on contact with air",
	"self-illuminated#don't cast world-lights onto this particle",
	"random horizontal mirroring",
	"random vertical mirroring"
};

static tag_proc_definition tag_procs[] =
{
	{ "shader_environment", SHADER_ENVIRONMENT_TAG, dump_environment_shader },
	{ "shader_stencilshadow", SHADER_STENCILSHADOW_TAG, dump_stencilshadow_shader },
	{ "particle_old", OLD_PARTICLE_DEFINITION_TAG, dump_particle_old },
	{ NULL, NONE, NULL }
};

static char format_buffer[256];

/* ---------- public code */

void dump_tag_table(char **arguments)
{
	tag_proc_definition const *tag_proc = NULL;
	tag_proc_definition const *definition;

	for (definition = tag_procs; definition->name; definition++)
	{
		if (!csstricmp(arguments[0], definition->name))
		{
			tag_proc = definition;
			break;
		}
	}

	if (!tag_proc)
	{
		error(_error_silent, "### ERROR unknown tag type '%s': choose one of the following:", arguments[0]);
		for (definition = tag_procs; definition->name; definition++)
		{
			error(_error_silent, "  %s", definition->name);
		}
	}
	else
	{
		char filename[1024];
		FILE *dump_file;

		csnzprintf(filename, sizeof(filename), "%s_dump.txt", tag_proc->name);
		dump_file = fopen(filename, "wt");
		if (dump_file)
		{
			void *index = tag_file_index_build(NULL, NULL, NULL, false);

			if (index)
			{
				tag_file_index_iterator iterator;
				tag_file_index_file file;

				printf("dumping tags of type '%s'...\n", tag_proc->name);

				match_assert(THIS_FILE, 216, tag_proc->tag_proc);
				tag_proc->tag_proc(dump_file, NONE);

				tag_file_index_iterator_new(&iterator, index, tag_proc->group_tag, NULL, false);
				while (tag_file_index_iterator_next(&iterator, &file))
				{
					long tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));

					if (tag_index != NONE)
					{
						printf("dumping %s...\n", tag_get_name(tag_index));
						tag_proc->tag_proc(dump_file, tag_index);
						tag_unload(tag_index);
					}
				}

				tag_file_index_free(index);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't build tag index!");
			}

			fclose(dump_file);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't write to dump file %s", filename);
		}
	}
}

/* ---------- private code */

static char const *format_enum(short value, enum_definition const *definition)
{
	match_assert(THIS_FILE, 263, definition);

	if (value >= 0 && value < definition->count)
	{
		return definition->strings[value];
	}

	return csprintf(format_buffer, "unknown #%d", value);
}

static char const *format_flags(word flags, flags_definition const *definition)
{
	bool first = true;
	long flag_index;

	match_assert(THIS_FILE, 284, definition);

	strcpy(format_buffer, "");
	for (flag_index = 0; flag_index < definition->count; flag_index++)
	{
		if (TEST_FLAG(flags, flag_index))
		{
			if (!first)
			{
				strcat(format_buffer, ", ");
			}
			strcat(format_buffer, definition->strings[flag_index]);
			first = false;
		}
	}

	return format_buffer;
}

static void dump_base_shader(FILE *file, long tag_index)
{
	shader *base_shader = NULL;

	if (tag_index != NONE)
	{
		base_shader = (shader *)tag_get(OLD_SHADER_DEFINITION_TAG, tag_index);
	}

	DUMP_FIELD("material type", "%s", base_shader, format_enum(base_shader->base.physics.material_type, &global_material_type_enum));
}

static void dump_stencilshadow_shader(FILE *file, long tag_index)
{
	shader_stencilshadow *shader = NULL;
	shader_environment_self_illumination_properties *self_illumination = NULL;
	bool valid;

	if (tag_index != NONE)
	{
		::shader *base_shader = (::shader *)tag_get(OLD_SHADER_DEFINITION_TAG, tag_index);

		shader = (shader_stencilshadow *)shader_get_and_verify_type(base_shader, _shader_type_stencilshadow);
	}
	valid = shader != NULL;

	DUMP_FIELD("name", "%s", valid, tag_get_name(tag_index));
	dump_base_shader(file, tag_index);
	DUMP_FIELD("flags", "%s", valid, format_flags(shader->stencilshadow.flags, &shader_stencilshadow_flags));
	DUMP_FIELD("changecolor", "%s", valid, shader->stencilshadow.change_color_map.name);
	DUMP_FIELD("bump map flags", "%s", valid, format_flags(shader->stencilshadow.bump_flags, &shader_bump_map_flags_definition));
	DUMP_FIELD("bump map scale", "%.3f, %.3f", valid, VECTOR2D_VALUES(shader->stencilshadow.bump_map_scale));
	DUMP_FIELD("bump map", "%s", valid, shader->stencilshadow.bump_map.name);
	DUMP_FIELD("base map", "%s", valid, shader->stencilshadow.base_map.name);
	DUMP_FIELD("detail map scale", "%.3f, %.3f", valid, VECTOR2D_VALUES(shader->stencilshadow.detail_map_scale));
	DUMP_FIELD("detail map", "%s", valid, shader->stencilshadow.detail_map.name);
	DUMP_FIELD("self illumination color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->stencilshadow.self_illumination_color));
	DUMP_FIELD("self illumination map", "%s", valid, shader->stencilshadow.self_illumination_map.name);
	DUMP_FIELD("environment map", "%s", valid, shader->stencilshadow.environment_map.name);
	DUMP_FIELD("reflection perpendicular brightness", "%.3f", valid, shader->stencilshadow.environment_map_view_perpendicular_brightness);
	DUMP_FIELD("reflection perpendicular tint color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->stencilshadow.environment_map_view_perpendicular_color));
	DUMP_FIELD("reflection parallel brightness", "%.3f", valid, shader->stencilshadow.environment_map_view_parallel_brightness);
	DUMP_FIELD("reflection parallel tint color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->stencilshadow.environment_map_view_parallel_color));
	DUMP_FIELD("specular perpendicular brightness", "%.3f", valid, shader->stencilshadow.specular_view_perpendicular_brightness);
	DUMP_FIELD("specular perpendicular tint color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->stencilshadow.specular_view_perpendicular_color));
	DUMP_FIELD("specular parallel brightness", "%.3f", valid, shader->stencilshadow.specular_view_parallel_brightness);
	DUMP_FIELD("specular parallel tint color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->stencilshadow.specular_view_parallel_color));

	if (shader && shader->stencilshadow.self_illuminations.count > 0)
	{
		self_illumination = TAG_BLOCK_GET_ELEMENT(&shader->stencilshadow.self_illuminations, 0, shader_environment_self_illumination_properties);
	}

	valid = self_illumination != NULL;

	DUMP_FIELD("self-illum radiosity power", "%.3f", valid, self_illumination->lightmap_emissive_power);
	DUMP_FIELD("self-illum flags", "%s", valid, format_flags(self_illumination->flags, &shader_environment_self_illumination_flags));
	DUMP_FIELD("self-illum primary on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->primary_on_color));
	DUMP_FIELD("self-illum primary off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->primary_off_color));
	DUMP_FIELD("self-illum primary anim function", "%s", valid, format_enum(self_illumination->primary_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum primary anim period", "%.3f", valid, self_illumination->primary_animation_period);
	DUMP_FIELD("self-illum primary anim phase", "%.3f", valid, self_illumination->primary_animation_phase);
	DUMP_FIELD("self-illum secondary on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->secondary_on_color));
	DUMP_FIELD("self-illum secondary off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->secondary_off_color));
	DUMP_FIELD("self-illum secondary anim function", "%s", valid, format_enum(self_illumination->secondary_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum secondary anim period", "%.3f", valid, self_illumination->secondary_animation_period);
	DUMP_FIELD("self-illum secondary anim phase", "%.3f", valid, self_illumination->secondary_animation_phase);
	DUMP_FIELD("self-illum plasma on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->plasma_on_color));
	DUMP_FIELD("self-illum plasma off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->plasma_off_color));
	DUMP_FIELD("self-illum plasma anim function", "%s", valid, format_enum(self_illumination->plasma_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum plasma anim period", "%.3f", valid, self_illumination->plasma_animation_period);
	DUMP_FIELD("self-illum plasma anim phase", "%.3f", valid, self_illumination->plasma_animation_phase);
	DUMP_FIELD("self-illum map scale", "%.3f", valid, self_illumination->map_scale);
	DUMP_FIELD("self-illum map", "%s", valid, self_illumination->map.name);
	DUMP_FIELD("self-illum bloom mask", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(self_illumination->bloom_color));
	DUMP_FIELD("diffuse bloom response", "%.3f", valid, shader->stencilshadow.bloom_diffuse);
	DUMP_FIELD("specular bloom response", "%.3f", valid, shader->stencilshadow.bloom_specular);
	fprintf(file, "\n");
}

static void dump_environment_shader(FILE *file, long tag_index)
{
	shader_environment *shader = NULL;
	bool valid;

	if (tag_index != NONE)
	{
		::shader *base_shader = (::shader *)tag_get(OLD_SHADER_DEFINITION_TAG, tag_index);

		shader = (shader_environment *)shader_get_and_verify_type(base_shader, _shader_type_environment);
	}
	valid = shader != NULL;

	DUMP_FIELD("name", "%s", valid, tag_get_name(tag_index));
	dump_base_shader(file, tag_index);
	DUMP_FIELD("flags", "%s", valid, format_flags(shader->environment.flags, &shader_environment_flags));
	DUMP_FIELD("type", "%s", valid, format_enum(shader->environment.type, &shader_environment_type_enum));
	DUMP_FIELD("lens flare spacing", "%.3f", valid, shader->environment.lens_flare_spacing);
	DUMP_FIELD("lens flare", "%s", valid, shader->environment.lens_flare.name);
	DUMP_FIELD("luminel-to-world", "%.3f", valid, shader->environment.lightmap_resolution_scale);
	DUMP_FIELD("bump map", "%s", valid, shader->environment.diffuse.bump_map.name);
	DUMP_FIELD("bump map flags", "%s", valid, format_flags(shader->environment.diffuse.bump_map_flags, &shader_bump_map_flags_definition));
	DUMP_FIELD("bump map scale", "%.3f", valid, shader->environment.diffuse.bump_map_scale);
	DUMP_FIELD("diffuse flags", "%s", valid, format_flags(shader->environment.diffuse.flags, &shader_environment_diffuse_flags));
	DUMP_FIELD("base map", "%s", valid, shader->environment.diffuse.base_map.name);
	DUMP_FIELD("detail map", "%s", valid, shader->environment.diffuse.primary_detail_map.name);
	DUMP_FIELD("detail scale", "%.3f", valid, shader->environment.diffuse.primary_detail_map_scale);
	DUMP_FIELD("detail function", "%s", valid, format_enum(shader->environment.diffuse.detail_map_function, &shader_environment_detail_function_enum));
	DUMP_FIELD("secondary detail map", "%s", valid, shader->environment.diffuse.secondary_detail_map.name);
	DUMP_FIELD("secondary detail scale", "%.3f", valid, shader->environment.diffuse.secondary_detail_map_scale);
	DUMP_FIELD("micro detail map", "%s", valid, shader->environment.diffuse.micro_detail_map.name);
	DUMP_FIELD("micro detail scale", "%.3f", valid, shader->environment.diffuse.micro_detail_map_scale);
	DUMP_FIELD("micro detail function", "%s", valid, format_enum(shader->environment.diffuse.micro_detail_map_function, &shader_environment_detail_function_enum));
	DUMP_FIELD("diffuse material color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.diffuse.material_color));
	DUMP_FIELD("u-anim func", "%s", valid, format_enum(shader->environment.diffuse.u_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("u-anim period", "%.3f", valid, shader->environment.diffuse.u_animation_period);
	DUMP_FIELD("u-anim scale", "%.3f", valid, shader->environment.diffuse.u_animation_scale);
	DUMP_FIELD("v-anim func", "%s", valid, format_enum(shader->environment.diffuse.v_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("v-anim period", "%.3f", valid, shader->environment.diffuse.v_animation_period);
	DUMP_FIELD("v-anim scale", "%.3f", valid, shader->environment.diffuse.v_animation_scale);

	valid = shader != NULL;

	DUMP_FIELD("self-illum radiosity power", "%.3f", valid, shader->environment.self_illumination.lightmap_emissive_power);
	DUMP_FIELD("self-illum flags", "%s", valid, format_flags(shader->environment.self_illumination.flags, &shader_environment_self_illumination_flags));
	DUMP_FIELD("self-illum primary on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.primary_on_color));
	DUMP_FIELD("self-illum primary off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.primary_off_color));
	DUMP_FIELD("self-illum primary anim function", "%s", valid, format_enum(shader->environment.self_illumination.primary_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum primary anim period", "%.3f", valid, shader->environment.self_illumination.primary_animation_period);
	DUMP_FIELD("self-illum primary anim phase", "%.3f", valid, shader->environment.self_illumination.primary_animation_phase);
	DUMP_FIELD("self-illum secondary on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.secondary_on_color));
	DUMP_FIELD("self-illum secondary off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.secondary_off_color));
	DUMP_FIELD("self-illum secondary anim function", "%s", valid, format_enum(shader->environment.self_illumination.secondary_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum secondary anim period", "%.3f", valid, shader->environment.self_illumination.secondary_animation_period);
	DUMP_FIELD("self-illum secondary anim phase", "%.3f", valid, shader->environment.self_illumination.secondary_animation_phase);
	DUMP_FIELD("self-illum plasma on color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.plasma_on_color));
	DUMP_FIELD("self-illum plasma off color", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.plasma_off_color));
	DUMP_FIELD("self-illum plasma anim function", "%s", valid, format_enum(shader->environment.self_illumination.plasma_animation_function, &global_periodic_functions_enum));
	DUMP_FIELD("self-illum plasma anim period", "%.3f", valid, shader->environment.self_illumination.plasma_animation_period);
	DUMP_FIELD("self-illum plasma anim phase", "%.3f", valid, shader->environment.self_illumination.plasma_animation_phase);
	DUMP_FIELD("self-illum map scale", "%.3f", valid, shader->environment.self_illumination.map_scale);
	DUMP_FIELD("self-illum map", "%s", valid, shader->environment.self_illumination.map.name);
	DUMP_FIELD("self-illum bloom mask", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.self_illumination.bloom_color));
	DUMP_FIELD("specular flags", "%s", valid, format_flags(shader->environment.specular.flags, &shader_environment_specular_flags));
	DUMP_FIELD("gloss", "%s", valid, format_enum(shader->environment.specular.gloss, &shader_environment_specular_gloss_enum));
	DUMP_FIELD("fresnel", "%s", valid, format_enum(shader->environment.specular.fresnel, &shader_environment_specular_fresnel_enum));
	DUMP_FIELD("diff bloom", "%.3f", valid, shader->environment.specular.bloom_diffuse);
	DUMP_FIELD("spec bloom", "%.3f", valid, shader->environment.specular.bloom_specular);
	DUMP_FIELD("specular brightness", "%.3f", valid, shader->environment.specular.brightness);
	DUMP_FIELD("specular perp tint", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.specular.view_perpendicular_color));
	DUMP_FIELD("specular para tint", "%.3f, %.3f, %.3f", valid, RGB_COLOR_VALUES(shader->environment.specular.view_parallel_color));
	DUMP_FIELD("reflection flags", "%s", valid, format_flags(shader->environment.reflection.flags, &shader_environment_reflection_flags));
	DUMP_FIELD("reflection type", "%s", valid, format_enum(shader->environment.reflection.type, &shader_environment_reflection_type_enum));
	DUMP_FIELD("reflection lightmap scale", "%.3f", valid, shader->environment.reflection.lightmap_brightness_scale);
	DUMP_FIELD("refl perp brightness", "%.3f", valid, shader->environment.reflection.view_perpendicular_brightness);
	DUMP_FIELD("refl para brightness", "%.3f", valid, shader->environment.reflection.view_parallel_brightness);
	DUMP_FIELD("reflection map", "%s", valid, shader->environment.reflection.map.name);
	fprintf(file, "\n");
}

static void dump_particle_old(FILE *file, long tag_index)
{
	old_particle_definition *particle = NULL;
	bool valid;

	if (tag_index != NONE)
	{
		particle = old_particle_definition_get(tag_index);
	}
	valid = particle != NULL;

	DUMP_FIELD("name", "%s", valid, tag_get_name(tag_index));
	DUMP_FIELD("flags", "%s", valid, format_flags((word)particle->flags, &particle_flags));
	DUMP_FIELD("bitmap", "%s", valid, particle->bitmap.name);
	DUMP_FIELD("physics", "%s", valid, particle->physics.name);
	DUMP_FIELD("lifespan_lower_bound", "%.3f", valid, particle->life_span_lower_bound);
	DUMP_FIELD("lifespan_upper_bound", "%.3f", valid, particle->life_span_upper_bound);
	DUMP_FIELD("fade in time", "%.3f", valid, particle->fade_in_time);
	DUMP_FIELD("fade out time", "%.3f", valid, particle->fade_out_time);
	DUMP_FIELD("collision effect", "%s", valid, particle->collision_effect.name);
	DUMP_FIELD("death effect", "%s", valid, particle->death_effect.name);
	DUMP_FIELD("minimum size:pixels", "%.3f", valid, particle->minimum_pixels);
	DUMP_FIELD("initial_radius_modifier", "%.3f", valid, particle->initial_radius_modifier);
	DUMP_FIELD("final_radius_modifier", "%.3f", valid, particle->final_radius_modifier);
	DUMP_FIELD("frames_per_second_lower_bound", "%.3f", valid, particle->frames_per_second_lower_bound);
	DUMP_FIELD("frames_per_second_upper_bound", "%.3f", valid, particle->frames_per_second_upper_bound);
	DUMP_FIELD("frames_per_second_contact_deterioration", "%.3f", valid, particle->frames_per_second_contact_deterioration);
	DUMP_FIELD("lod_falloff", "%.3f", valid, particle->lod_falloff);
	DUMP_FIELD("lod_cutoff", "%.3f", valid, particle->lod_cutoff);
	DUMP_FIELD("first_sequence_index", "%d", valid, particle->first_sequence_index);
	DUMP_FIELD("initial_sequence_count", "%d", valid, particle->initial_sequence_count);
	DUMP_FIELD("looping_sequence_count", "%d", valid, particle->looping_sequence_count);
	DUMP_FIELD("final_sequence_count", "%d", valid, particle->final_sequence_count);
	DUMP_FIELD("orientation", "%s", valid, format_enum(particle->sprite_orientation, &global_sprite_render_orientations_enum));
	fprintf(file, "\n");
}
