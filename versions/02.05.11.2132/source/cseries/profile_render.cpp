/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_profile.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particles.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/render.h"
#include "render/render_lod.h"
#include "render/render_visibility.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

enum
{
	k_profile_render_history = 900,
	k_profile_render_value_count = 64,
	k_profile_render_legend_count = 16
};

enum
{
	_profile_graph_pass_lines = 0,
	_profile_graph_pass_text,
	k_profile_graph_pass_count
};

static real const k_profile_graph_seconds = 10.0f;

/* ---------- macros */

#define THIS_FILE "\\prophets\\source\\cseries\\profile_render.cpp"

/* ---------- types */

struct profile_value
{
	unsigned long identifier;
	char const *name;
	long display_type;
	real_rgb_color color;
	real value_scale;
	unsigned long cumulative_identifier;
	long cumulative_index;
	long history_next_index;
	long history_count;
	real history_values[k_profile_render_history];
	long history_occurrences[k_profile_render_history];
	real history_value_total;
	long history_occurrence_total;
	real current_value;
	long current_occurrence;
	real average_value;
	real average_occurrence;
	real peak_value;
	long peak_occurrence;
};

struct profile_legend
{
	char const *name;
	real_rgb_color color;
	real value;
	real value_scale;
};

struct profile_sample
{
	long interval_index;
	real timestamp;
};

struct s_profile_render_globals
{
	bool submitting;
	char mode_name[256];
	long legend_count;
	profile_legend legends[k_profile_render_legend_count];
	long value_count;
	long old_value_count;
	profile_value values[k_profile_render_value_count];
	long sample_next_index;
	long sample_count;
	profile_sample samples[k_profile_render_history];
};

/* ---------- prototypes */

static long profile_render_find_value(unsigned long identifier);
static void profile_render_build_cumulative_indices(long value_index);
static real profile_render_get_historical_cumulative_value(long value_index, long history_index, real minimum_value, unsigned long *recursion_bitvector);
void havok_profile_display(char *buffer);

/* ---------- globals */

bool profile_graph = true;
real profile_graph_zoom = 1.0f;
real profile_graph_speed = 1.0f;
bool profile_list = true;
long profile_list_count = 20;

static s_profile_render_globals profile_render_globals;

/* ---------- public code */

void profile_render_reset(void)
{
	csmemset(&profile_render_globals, 0, sizeof(profile_render_globals));
}

void profile_render_submit_begin(char const *mode_name, long interval_index, real timestamp)
{
	profile_sample *sample;

	match_assert(THIS_FILE, 143, !profile_render_globals.submitting);
	match_assert(THIS_FILE, 145, mode_name);

	csstrnzcpy(profile_render_globals.mode_name, mode_name, sizeof(profile_render_globals.mode_name));
	csstrupr(profile_render_globals.mode_name);

	match_assert(THIS_FILE, 150, profile_render_globals.sample_next_index>=0 && profile_render_globals.sample_next_index<k_profile_render_history);
	sample = &profile_render_globals.samples[profile_render_globals.sample_next_index];
	profile_render_globals.sample_next_index = (profile_render_globals.sample_next_index + 1) % k_profile_render_history;
	profile_render_globals.sample_count = MIN(profile_render_globals.sample_count + 1, k_profile_render_history);

	csmemset(sample, 0, sizeof(*sample));
	sample->interval_index = interval_index;
	sample->timestamp = timestamp;

	profile_render_globals.legend_count = 0;
	profile_render_globals.old_value_count = profile_render_globals.value_count;
	profile_render_globals.value_count = 0;
	profile_render_globals.submitting = true;
}

void profile_render_submit_value(unsigned long identifier, char const *name, long display_type, real_rgb_color const *color, unsigned long cumulative_identifier, real current_value, long current_occurrence, real value_scale)
{
	long value_index = profile_render_find_value(identifier);

	if (value_index != NONE)
	{
		profile_value *value = &profile_render_globals.values[value_index];

		match_assert(THIS_FILE, 190, value_index>=0 && value_index<profile_render_globals.value_count);
		match_assert(THIS_FILE, 191, value->identifier==identifier);
		match_assert(THIS_FILE, 192, value_scale>0.0f);

		value->name = name;
		value->display_type = display_type;
		value->color = *color;
		value->cumulative_identifier = cumulative_identifier;
		value->value_scale = value_scale;
		value->current_value = current_value;
		value->current_occurrence = current_occurrence;

		match_assert(THIS_FILE, 206, value->history_next_index>=0 && value->history_next_index<k_profile_render_history);

		if (value->history_count == k_profile_render_history)
		{
			value->history_value_total -= value->history_values[value->history_next_index];
			value->history_occurrence_total -= value->history_occurrences[value->history_next_index];

			value->history_value_total = MAX(value->history_value_total, 0.0f);
			value->history_occurrence_total = MAX(value->history_occurrence_total, 0);
		}
		else
		{
			match_assert(THIS_FILE, 219, value->history_count>=0 && value->history_count<k_profile_render_history);
			value->history_count++;
		}

		value->history_values[value->history_next_index] = current_value;
		value->history_occurrences[value->history_next_index] = current_occurrence;
		value->history_value_total += current_value;
		value->history_occurrence_total += current_occurrence;
		value->history_next_index = (value->history_next_index + 1) % k_profile_render_history;

		value->average_value = value->history_value_total / value->history_count;
		value->average_occurrence = (real)(value->history_occurrence_total / value->history_count);

		value->peak_value = MAX(value->peak_value, current_value);
		value->peak_occurrence = MAX(value->peak_occurrence, current_occurrence);
	}
}

void profile_render_submit_legend(char const *name, real_rgb_color const *color, real value, real value_scale)
{
	profile_legend *legend = &profile_render_globals.legends[profile_render_globals.legend_count];

	match_assert(THIS_FILE, 249, name);
	match_assert(THIS_FILE, 250, color);

	match_assert(THIS_FILE, 252, profile_render_globals.legend_count<k_profile_render_legend_count);
	profile_render_globals.legend_count++;

	legend->name = name;
	legend->color = *color;
	legend->value = value;
	legend->value_scale = value_scale;
}

void profile_render_submit_end(void)
{
	long value_index;

	match_assert(THIS_FILE, 266, profile_render_globals.submitting);

	profile_render_globals.old_value_count = 0;
	profile_render_globals.submitting = false;

	for (value_index = 0; value_index < profile_render_globals.value_count; value_index++)
	{
		profile_render_globals.values[value_index].cumulative_index = NONE;
	}

	for (value_index = 0; value_index < profile_render_globals.value_count; value_index++)
	{
		profile_render_build_cumulative_indices(value_index);
	}
}

void profile_render(void)
{
	char buffer[8192];
	long current_line_index = 0;

	if (profile_summary_enabled)
	{
		s_particle_information const *particle_information = &c_particle::g_particle_information;
		effects_information effects_information;
		objects_information objects_information;
		s_system_memory_information memory_information;

		interface_set_bitmap_text_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, 5, 0);

		objects_information_get(&objects_information);
		system_memory_information_get(&memory_information);
		effects_information_get(&effects_information);

		strcpy(buffer, "");

		if (profile_summary_objects_enabled)
		{
			sprintf(buffer + strlen(buffer), "% 6.1fk free of % 6.1fk total|n",
				memory_information.free / 1024.0f,
				memory_information.total / 1024.0f);
			sprintf(buffer + strlen(buffer), "% 5d active of % 5d objects (% 3.1f%% used)|n",
				objects_information.active_object_count,
				objects_information.object_count,
				100.0f * objects_information.used_memory);
			sprintf(buffer + strlen(buffer), "%d/%d bipeds %d/%d vehicles %d/%d items |n",
				object_count(_object_mask_biped, FLAG(_object_header_active_bit)),
				object_count(_object_mask_biped, 0),
				object_count(_object_mask_vehicle, FLAG(_object_header_active_bit)),
				object_count(_object_mask_vehicle, 0),
				object_count(_object_mask_item, FLAG(_object_header_active_bit)),
				object_count(_object_mask_item, 0));
			havok_profile_display(buffer);
		}

		if (profile_summary_graphics_enabled)
		{
			sprintf(buffer + strlen(buffer), "%d lights (%d active) %d lit obj %d shadow obj|n",
				global_profile_lights_total,
				global_profile_lights_active,
				global_profile_objects_lit,
				global_profile_objects_shadow_casting);
			sprintf(buffer + strlen(buffer), "% 5d active of % 5d effects (%5d locations)|n",
				effects_information.active_effect_count,
				effects_information.effect_count,
				effects_information.location_count);
			sprintf(buffer + strlen(buffer), "% 5d particles|n", old_particle_data->actual_count);
			sprintf(buffer + strlen(buffer), "% 5d emitters % 5d/% 5d particles % 5d physics % 5d collision|n",
				particle_information->m_system_count,
				particle_information->m_active_particle_count,
				particle_information->m_allocated_particle_count,
				particle_information->m_physics_particle_count,
				particle_information->m_colliding_particle_count);
		}

		if (profile_summary_ai_enabled)
		{
			ai_profile_display(buffer);
		}

		if (profile_summary_graphics_enabled)
		{
			render_lod_profile_display(buffer);
		}

		if (profile_summary_ai_enabled)
		{
			collision_log_display(buffer);
		}

		if (profile_summary_graphics_enabled)
		{
			visibility_profile_display(buffer);
		}

		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);

		{
			char const *ptr = buffer;

			while ((ptr = strstr(ptr, "|n")) != NULL)
			{
				current_line_index++;
				ptr += strlen("|n");
			}
		}
	}

	if (profile_global_enable)
	{
		long line_height = font_get_line_height(_terminal_font, false) - 3;

		interface_set_bitmap_text_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, 5, 0);

		if (profile_list && profile_render_globals.sample_count > 0)
		{
			static short const tab_stops[] = { 300, 400, 500, 600 };
			rectangle2d bounds = render.camera.window_bounds;
			char buffer[1024];
			long value_index;

			offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			bounds.y0 += line_height * current_line_index;

			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));

			csnzprintf(buffer, sizeof(buffer), "|l%s|t|rcurrent|taverage|tpeak|n", profile_render_globals.mode_name);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
			current_line_index++;
			bounds.y0 += line_height;

			for (value_index = 0; value_index < MIN(profile_render_globals.value_count, profile_list_count); value_index++)
			{
				profile_value const *value = &profile_render_globals.values[value_index];

				switch (value->display_type)
				{
				case _profile_display_type_time:
					if (value->current_occurrence != 0 || value->peak_occurrence != 0)
					{
						csnzprintf(buffer, sizeof(buffer), "|l%s|t|r%5.2f/%4ld|t%5.2f/%4.0f|t%5.2f/%4ld|n",
							value->name,
							value->current_value,
							value->current_occurrence,
							value->average_value,
							value->average_occurrence,
							value->peak_value,
							value->peak_occurrence);
					}
					else
					{
						csnzprintf(buffer, sizeof(buffer), "|l%s|t|r%5.2f     |t%5.2f     |t%5.2f     |n",
							value->name,
							value->current_value,
							value->average_value,
							value->peak_value);
					}
					break;
				case _profile_display_type_count:
					csnzprintf(buffer, sizeof(buffer), "|l%s|t|r%8.0f|t%8.0f|t%8.0f|n",
						value->name,
						value->current_value,
						value->average_value,
						value->peak_value);
					break;
				default:
					match_unreachable(THIS_FILE, 475);
					break;
				}

				rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer, &value->color);
				current_line_index++;
				bounds.y0 += line_height;
			}

			draw_string_set_tab_stops(tab_stops, 0);
		}

		if (profile_graph && profile_render_globals.sample_count > 0)
		{
			long newest_sample_index = (profile_render_globals.sample_next_index + k_profile_render_history - 1) % k_profile_render_history;
			real current_time = profile_render_globals.samples[newest_sample_index].timestamp;
			real inset = 0.1f;
			rectangle2d screen_bounds;
			real_rectangle2d projected_bounds;
			real_rectangle2d graph_view_bounds; /* set but never used */
			real_rectangle2d graph_bounds;
			long pass_type;

			rasterizer_get_screen_bounds(&screen_bounds);
			projected_bounds = render.projection.projection_bounds;

			graph_view_bounds.x0 = projected_bounds.x0 - inset;
			graph_view_bounds.x1 = projected_bounds.x1 + inset;
			graph_view_bounds.y0 = projected_bounds.y1 + inset;
			graph_view_bounds.y1 = projected_bounds.y0 - inset;

			graph_bounds.x0 = screen_bounds.x0 + (screen_bounds.x1 - screen_bounds.x0) * inset;
			graph_bounds.x1 = screen_bounds.x1 - (screen_bounds.x1 - screen_bounds.x0) * inset;
			graph_bounds.y0 = screen_bounds.y0 + (screen_bounds.y1 - screen_bounds.y0) * inset;
			graph_bounds.y1 = screen_bounds.y1 - (screen_bounds.y1 - screen_bounds.y0) * inset;

			for (pass_type = 0; pass_type < k_profile_graph_pass_count; pass_type++)
			{
				bool draw_text;

				if (pass_type == _profile_graph_pass_lines)
				{
					rasterizer_debug_immediate_end();
					draw_text = false;
					rasterizer_debug_immediate_begin_screenspace();
				}
				else
				{
					rasterizer_debug_immediate_end_screenspace();
					draw_text = true;
					rasterizer_debug_immediate_begin();
				}

				if (!draw_text)
				{
					point2d point0;
					point2d point1;

					point0.x = (short)graph_bounds.x0;
					point0.y = (short)graph_bounds.y1;
					point1.x = (short)graph_bounds.x1;
					point1.y = (short)graph_bounds.y1;

					rasterizer_debug_immediate_line_screenspace(&point0, &point1, global_real_rgb_white, NULL);
				}

				for (long legend_index = 0; legend_index < profile_render_globals.legend_count; legend_index++)
				{
					profile_legend const *legend = &profile_render_globals.legends[legend_index];
					real scaled_value;
					point2d line_points[2];
					rectangle2d string_bounds;

					match_assert(THIS_FILE, 563, legend->name);
					match_assert(THIS_FILE, 564, legend->value_scale>0.0f);

					scaled_value = PIN(profile_graph_zoom * legend->value / legend->value_scale, 0.0f, 1.0f);

					line_points[0].x = (short)(graph_bounds.x0 - 30.0f);
					line_points[0].y = (short)real_to_long_round(graph_bounds.y1 - (graph_bounds.y1 - graph_bounds.y0) * scaled_value);
					line_points[1].x = line_points[0].x + 20;
					line_points[1].y = line_points[0].y;

					if (draw_text)
					{
						string_bounds.x0 = line_points[1].x;
						string_bounds.x1 = render.camera.window_bounds.x1;
						string_bounds.y0 = line_points[1].y - line_height / 2;
						string_bounds.y1 = string_bounds.y0 + line_height;

						rasterizer_draw_string(&string_bounds, NULL, NULL, 0, legend->name, &legend->color);
					}
					else
					{
						rasterizer_debug_immediate_line_screenspace(&line_points[0], &line_points[1], &legend->color, NULL);
					}
				}

				if (!draw_text)
				{
					real history_duration = k_profile_graph_seconds / MAX(profile_graph_speed, 0.01f);
					short screen_point_counts[k_profile_render_value_count];
					point2d screen_points[k_profile_render_value_count][k_profile_render_history];
					long history_index;

					csmemset(screen_point_counts, 0, sizeof(screen_point_counts));

					for (history_index = 0; history_index < profile_render_globals.sample_count; history_index++)
					{
						long sample_index = (profile_render_globals.sample_next_index + k_profile_render_history - (history_index + 1)) % k_profile_render_history;
						profile_sample const *sample = &profile_render_globals.samples[sample_index];

						if (current_time - sample->timestamp < history_duration)
						{
							long width = (long)(graph_bounds.x1 - graph_bounds.x0);
							real sample_cycle = sample->timestamp / history_duration;
							real current_cycle = current_time / history_duration;
							long sample_pixel_offset = real_to_long_round(fmod(sample_cycle, 1.0f) * width);
							long current_pixel_offset = real_to_long_round(fmod(current_cycle, 1.0f) * width);
							long delta_pixels = current_pixel_offset - sample_pixel_offset;
							long screen_x;
							long value_index;

							if (delta_pixels < 0 || (delta_pixels < width / 2 && current_cycle - sample_cycle >= 0.5f))
							{
								delta_pixels += width;
							}

							screen_x = (long)(graph_bounds.x1 - delta_pixels);

							for (value_index = 0; value_index < profile_render_globals.value_count; value_index++)
							{
								profile_value const *value = &profile_render_globals.values[value_index];

								if (history_index < value->history_count)
								{
									real minimum_cumulative_value = value->value_scale / ((graph_bounds.y1 - graph_bounds.y0) * profile_graph_zoom);
									unsigned long recursion_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_profile_render_value_count)];
									real historical_value;
									point2d screen_point;

									csmemset(recursion_bitvector, 0, sizeof(unsigned long) * BIT_VECTOR_SIZE_IN_LONGS(profile_render_globals.value_count));
									historical_value = profile_render_get_historical_cumulative_value(value_index, history_index, minimum_cumulative_value, recursion_bitvector);
									historical_value = PIN(profile_graph_zoom * historical_value / value->value_scale, 0.0f, 1.0f);

									screen_point.x = (short)screen_x;
									screen_point.y = (short)real_to_long_round(graph_bounds.y1 - (graph_bounds.y1 - graph_bounds.y0) * historical_value);

									match_assert(THIS_FILE, 654, screen_point_counts[value_index]<k_profile_render_history);
									screen_points[value_index][screen_point_counts[value_index]] = screen_point;
									screen_point_counts[value_index]++;
								}
							}
						}
					}

					for (long value_index = profile_render_globals.value_count - 1; value_index >= 0; value_index--)
					{
						profile_value const *value = &profile_render_globals.values[value_index];

						if (screen_point_counts[value_index] >= 2)
						{
							rasterizer_debug_immediate_linestrip_screenspace(screen_points[value_index], screen_point_counts[value_index], &value->color);
						}
					}
				}
			}
		}
	}
}

/* ---------- private code */

static long profile_render_find_value(unsigned long identifier)
{
	long found_value_index = NONE;
	long test_value_index;

	match_assert(THIS_FILE, 745, profile_render_globals.submitting);

	if (profile_render_globals.value_count < k_profile_render_value_count)
	{
		long new_value_index = profile_render_globals.value_count;
		profile_value *new_value = &profile_render_globals.values[new_value_index];
		long old_value_index = NONE;

		for (test_value_index = 0; test_value_index < profile_render_globals.old_value_count; test_value_index++)
		{
			if (identifier == profile_render_globals.values[profile_render_globals.value_count + test_value_index].identifier)
			{
				old_value_index = test_value_index;
				break;
			}
		}

		if (old_value_index == 0)
		{
			/* it is where it was in the last interval */
		}
		else if (old_value_index != NONE)
		{
			profile_value temp_value = profile_render_globals.values[profile_render_globals.value_count + old_value_index];

			csmemmove(new_value + 1, new_value, old_value_index * sizeof(profile_value));
			*new_value = temp_value;
		}
		else
		{
			if (profile_render_globals.old_value_count > 0)
			{
				long room_for_old_values = k_profile_render_value_count - (profile_render_globals.value_count + 1);
				long values_to_move = MIN(profile_render_globals.old_value_count, room_for_old_values);

				if (values_to_move > 0)
				{
					csmemmove(new_value + 1, new_value, values_to_move * sizeof(profile_value));
				}
			}

			csmemset(new_value, 0, sizeof(*new_value));
			new_value->identifier = identifier;
		}

		found_value_index = new_value_index;
		profile_render_globals.old_value_count--;
		profile_render_globals.value_count++;
	}

	return found_value_index;
}

static void profile_render_build_cumulative_indices(long value_index)
{
	profile_value *value = &profile_render_globals.values[value_index];

	match_assert(THIS_FILE, 824, value_index>=0 && value_index<profile_render_globals.value_count);

	if (value->cumulative_identifier != NONE && value->cumulative_index == NONE)
	{
		long cumulative_index = NONE;
		long test_value_index;

		for (test_value_index = 0; test_value_index < profile_render_globals.value_count; test_value_index++)
		{
			if (profile_render_globals.values[test_value_index].identifier == value->cumulative_identifier)
			{
				cumulative_index = test_value_index;
				break;
			}
		}

		if (cumulative_index != NONE)
		{
#ifdef DEBUG
			long loop_index;
#endif

			value->cumulative_index = cumulative_index;

#ifdef DEBUG
			/* the values must not add up in a circle */
			loop_index = cumulative_index;
			while (loop_index != NONE)
			{
				match_assert(THIS_FILE, 853, loop_index>=0 && loop_index<profile_render_globals.value_count);
				match_assert(THIS_FILE, 854, loop_index!=value_index);
				loop_index = profile_render_globals.values[loop_index].cumulative_index;
			}
#endif
		}
		else
		{
			match_vwarn(THIS_FILE, 863, false, NULL);
		}
	}
}

static real profile_render_get_historical_cumulative_value(long value_index, long history_index, real minimum_value, unsigned long *recursion_bitvector)
{
	profile_value const *value = &profile_render_globals.values[value_index];
	real current_value = 0.0f;

	match_assert(THIS_FILE, 879, value_index>=0 && value_index<profile_render_globals.value_count);

	match_assert(THIS_FILE, 882, !BIT_VECTOR_TEST_FLAG(recursion_bitvector, value_index));
	BIT_VECTOR_SET_FLAG(recursion_bitvector, value_index, true);

	if (history_index < value->history_count)
	{
		long sample_index;

		match_assert(THIS_FILE, 890, value->history_next_index>=0 && value->history_next_index<k_profile_render_history);
		sample_index = (value->history_next_index + k_profile_render_history - (history_index + 1)) % k_profile_render_history;
		current_value = value->history_values[sample_index];
	}

	if (value->cumulative_index != NONE)
	{
		real cumulative_value = profile_render_get_historical_cumulative_value(value->cumulative_index, history_index, minimum_value, recursion_bitvector);

		current_value += MAX(cumulative_value, minimum_value);
	}

	return current_value;
}
