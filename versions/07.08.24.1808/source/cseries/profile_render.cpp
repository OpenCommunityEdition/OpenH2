/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_profile.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/profile_render.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "interface/interface.h"
#include "interface/terminal.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/havok_profile.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "text/draw_string.h"
#include "text/font_group.h"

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

#define THIS_FILE "..\\cseries\\profile_render.cpp"

/* ---------- types */

struct profile_value
{
	unsigned long identifier;
	char const *name;
	long display_type;
	real_argb_color color;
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
	__int64 interval_cycles;
	__int64 perf_counters[2];
};

struct profile_legend
{
	char const *name;
	real_argb_color color;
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
	long display_count;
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
static long profile_render_find_existing_value(unsigned long identifier);
static void profile_render_build_cumulative_indices(long value_index);
#ifndef TAG_BUILD
static real profile_render_get_historical_cumulative_value(long value_index, long history_index, real minimum_value, unsigned long *recursion_bitvector);
#endif

/* ---------- globals */

bool profile_global_dont_render;
bool profile_graph = true;
real profile_graph_zoom = 1.0f;
real profile_graph_speed = 1.0f;
bool profile_list = true;
long profile_list_default_count = 20;

static s_profile_render_globals profile_render_globals;

/* ---------- public code */

void profile_render_reset(void)
{
	csmemset(&profile_render_globals, 0, sizeof(profile_render_globals));
}

void profile_render_submit_begin(char const *mode_name, long display_count, long interval_index, real timestamp)
{
	profile_sample *sample;

	match_assert(THIS_FILE, 171, !profile_render_globals.submitting);
	match_assert(THIS_FILE, 173, mode_name);

	csstrnzcpy(profile_render_globals.mode_name, mode_name, sizeof(profile_render_globals.mode_name));
	csstrnupr(profile_render_globals.mode_name, sizeof(profile_render_globals.mode_name));
	profile_render_globals.display_count = display_count == NONE ? profile_list_default_count : display_count;

	match_assert(THIS_FILE, 179, profile_render_globals.sample_next_index>=0 && profile_render_globals.sample_next_index<k_profile_render_history);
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

		match_assert(THIS_FILE, 219, value_index>=0 && value_index<profile_render_globals.value_count);
		match_assert(THIS_FILE, 220, value->identifier==identifier);
		match_assert(THIS_FILE, 221, value_scale>0.0f);

		value->name = name;
		value->display_type = display_type;
		value->color.rgb = *color;
		value->color.alpha = 1.0f;
		value->cumulative_identifier = cumulative_identifier;
		value->value_scale = value_scale;
		value->current_value = current_value;
		value->current_occurrence = current_occurrence;

		match_assert(THIS_FILE, 236, value->history_next_index>=0 && value->history_next_index<k_profile_render_history);

		if (value->history_count == k_profile_render_history)
		{
			value->history_value_total -= value->history_values[value->history_next_index];
			value->history_occurrence_total -= value->history_occurrences[value->history_next_index];

			value->history_value_total = MAX(value->history_value_total, 0.0f);
			value->history_occurrence_total = MAX(value->history_occurrence_total, 0);
		}
		else
		{
			match_assert(THIS_FILE, 249, value->history_count>=0 && value->history_count<k_profile_render_history);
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

		value->perf_counters[0] = 0;
		value->perf_counters[1] = 0;
	}
}

void profile_render_submit_perf_counters(unsigned long identifier, __int64 cycles_elapsed, __int64 perf_counter0, __int64 perf_counter1)
{
	long value_index = profile_render_find_existing_value(identifier);

	if (value_index != NONE)
	{
		profile_value *value = &profile_render_globals.values[value_index];

		match_assert(THIS_FILE, 286, value_index>=0 && value_index<profile_render_globals.value_count);
		match_assert(THIS_FILE, 287, value->identifier==identifier);

		value->interval_cycles = cycles_elapsed;
		value->perf_counters[0] = perf_counter0;
		value->perf_counters[1] = perf_counter1;
	}
}

void profile_render_submit_legend(char const *name, real_rgb_color const *color, real value, real value_scale)
{
	profile_legend *legend = &profile_render_globals.legends[profile_render_globals.legend_count];

	match_assert(THIS_FILE, 306, name);
	match_assert(THIS_FILE, 307, color);

	match_assert(THIS_FILE, 309, profile_render_globals.legend_count<k_profile_render_legend_count);
	profile_render_globals.legend_count++;

	legend->name = name;
	legend->color.rgb = *color;
	legend->color.alpha = 1.0f;
	legend->value = value;
	legend->value_scale = value_scale;
}

void profile_render_submit_end(void)
{
	long value_index;

	match_assert(THIS_FILE, 324, profile_render_globals.submitting);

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

bool compare_profile_render_globals_values(long value_index0, long value_index1, void const *compare_data)
{
	profile_value const *value0 = &profile_render_globals.values[value_index0];
	profile_value const *value1 = &profile_render_globals.values[value_index1];

	return value1->current_value > value0->current_value;
}

void profile_render_dump_current_frame_info(real frame_msec)
{
	char dump_name[256];
	s_file_reference dump_file;
	unsigned long error_code;

	profile_generate_dump_file_reference(&dump_file, ".txt");
	file_reference_get_fullpath(&dump_file, dump_name);

	if (file_create(&dump_file) && file_open(&dump_file, FLAG(_permission_write_bit), &error_code))
	{
		long index_list[k_profile_render_value_count];

		terminal_printf(global_real_argb_violet, "profile dumping %s", dump_name);

		file_printf(&dump_file, "map name: %s\r\nframe time: %.2f ms\r\n", scenario_get_name(), frame_msec);
		file_printf(&dump_file, "section\t                                              times / # occurrences\r\n");

		for (long index = 0; index < k_profile_render_value_count; index++)
		{
			index_list[index] = index;
		}

		qsort_4byte(index_list, profile_render_globals.value_count, compare_profile_render_globals_values, NULL);

		for (long index = 0; index < profile_render_globals.value_count; index++)
		{
			long value_index = index_list[index];
			profile_value const *value = &profile_render_globals.values[value_index];

			switch (value->display_type)
			{
			case _profile_display_type_time:
				if (value->current_occurrence != 0 || value->peak_occurrence != 0)
				{
					file_printf(&dump_file, "%-50s   %6.2f / %4ld\r\n", value->name, value->current_value, value->current_occurrence);
				}
				else
				{
					file_printf(&dump_file, "%-50s   %6.2f\r\n", value->name, value->current_value);
				}
				break;
			case _profile_display_type_count:
				file_printf(&dump_file, "%-50s   %6.2f\r\n", value->name, value->current_value);
				break;
			default:
				match_unreachable(THIS_FILE, 432);
				break;
			}
		}

		file_close(&dump_file);
	}

	main_save_core_name(dump_name);
}

#ifdef TAG_BUILD

/* the tools do not draw the summary, the graph and the list of the profile values */
void profile_render(void)
{
}

#else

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

		csstrnzcpy(buffer, "", sizeof(buffer));

		if (profile_summary_objects_enabled)
		{
			unsigned long moving_mask = FLAG(_object_header_requires_motion_bit);
			unsigned long awake_mask = FLAG(_object_header_active_bit) | FLAG(_object_header_awake_bit);
			unsigned long active_mask = FLAG(_object_header_active_bit);

			csnzappendf(buffer, sizeof(buffer), "% 6.1fk free of % 6.1fk total|n",
				memory_information.free / 1024.0f,
				memory_information.total / 1024.0f);
			csnzappendf(buffer, sizeof(buffer), "% 5d active of % 5d objects (% 3.1f%% used)|n",
				objects_information.active_object_count,
				objects_information.object_count,
				100.0f * objects_information.used_memory);
			csnzappendf(buffer, sizeof(buffer), "% 5d active-garbage % 5d slots-free % 3.1f%% contiguous-free|n",
				objects_information.active_garbage_count,
				objects_information.free_object_count,
				100.0f * objects_information.contiguous_free_memory);
			csnzappendf(buffer, sizeof(buffer), "%d/%d/%d/%d bipeds %d/%d/%d/%d creatures %d/%d/%d/%d vehicles|n",
				object_count(_object_mask_biped, moving_mask),
				object_count(_object_mask_biped, awake_mask),
				object_count(_object_mask_biped, active_mask),
				object_count(_object_mask_biped, 0),
				object_count(_object_mask_creature, moving_mask),
				object_count(_object_mask_creature, awake_mask),
				object_count(_object_mask_creature, active_mask),
				object_count(_object_mask_creature, 0),
				object_count(_object_mask_vehicle, moving_mask),
				object_count(_object_mask_vehicle, awake_mask),
				object_count(_object_mask_vehicle, active_mask),
				object_count(_object_mask_vehicle, 0));
			csnzappendf(buffer, sizeof(buffer), "%d/%d/%d/%d items %d/%d/%d/%d crates|n",
				object_count(_object_mask_item, moving_mask),
				object_count(_object_mask_item, awake_mask),
				object_count(_object_mask_item, active_mask),
				object_count(_object_mask_item, 0),
				object_count(_object_mask_crate, moving_mask),
				object_count(_object_mask_crate, awake_mask),
				object_count(_object_mask_crate, active_mask),
				object_count(_object_mask_crate, 0));

			havok_profile_display(buffer, sizeof(buffer));
		}

		if (profile_summary_graphics_enabled)
		{
			csnzappendf(buffer, sizeof(buffer), "%d lights (%d active) %d lit obj %d shadow obj|n",
				global_profile_lights_total,
				global_profile_lights_active,
				global_profile_objects_lit,
				global_profile_objects_shadow_casting);
			csnzappendf(buffer, sizeof(buffer), "% 5d active of % 5d effects (%5d locations)|n",
				effects_information.active_effect_count,
				effects_information.effect_count,
				effects_information.location_count);
			csnzappendf(buffer, sizeof(buffer), "% 5d emitters % 5d/% 5d particles % 5d physics %d/%d collision|n",
				particle_information->m_emitter_count,
				particle_information->m_active_particle_count,
				particle_information->m_allocated_particle_count,
				particle_information->m_physics_particle_count,
				particle_information->m_colliding_particle_count,
				particle_information->m_collision_particle_count);
		}

		if (profile_summary_ai_enabled)
		{
			ai_profile_display(buffer, sizeof(buffer));
		}

		if (profile_summary_ai_enabled)
		{
			/* whatever was here is compiled out */
		}

		if (profile_summary_ai_enabled)
		{
			collision_log_display(buffer, sizeof(buffer));
		}

		if (profile_summary_graphics_enabled)
		{
			visibility_profile_display(buffer, sizeof(buffer));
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

	if (profile_global_enable && !profile_global_dont_render)
	{
		long line_height = font_get_line_height(_terminal_font) - 3;

		interface_set_bitmap_text_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, 5, 0);

		if (profile_list && profile_render_globals.sample_count > 0)
		{
			static short const tab_stops[] = { 300, 400, 500, 600 };
			rectangle2d bounds = render.camera.window_bounds;
			char buffer[1024];

			offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			bounds.y0 += line_height * current_line_index;

			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));

			csnzprintf(buffer, sizeof(buffer), "|l%s|t|rcurrent|taverage|tpeak|n", profile_render_globals.mode_name);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
			current_line_index++;
			bounds.y0 += line_height;

			for (long value_index = 0; value_index < MIN(profile_render_globals.value_count, profile_render_globals.display_count); value_index++)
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
					match_unreachable(THIS_FILE, 606);
					break;
				}

				rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer, &value->color.rgb);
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
					rasterizer_debug_end();
					draw_text = false;
					rasterizer_debug_begin_screenspace();
				}
				else
				{
					rasterizer_debug_end_screenspace();
					draw_text = true;
					rasterizer_debug_begin(true);
				}

				if (!draw_text)
				{
					point2d point0;
					point2d point1;

					point0.x = (short)graph_bounds.x0;
					point0.y = (short)graph_bounds.y1;
					point1.x = (short)graph_bounds.x1;
					point1.y = (short)graph_bounds.y1;

					rasterizer_debug_line_screenspace(&point0, &point1, global_real_argb_white, NULL);
				}

				for (long legend_index = 0; legend_index < profile_render_globals.legend_count; legend_index++)
				{
					profile_legend const *legend = &profile_render_globals.legends[legend_index];
					real scaled_value;
					point2d line_points[2];
					rectangle2d string_bounds;

					match_assert(THIS_FILE, 694, legend->name);
					match_assert(THIS_FILE, 695, legend->value_scale>0.0f);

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

						rasterizer_draw_string(&string_bounds, NULL, NULL, 0, legend->name, &legend->color.rgb);
					}
					else
					{
						rasterizer_debug_line_screenspace(&line_points[0], &line_points[1], &legend->color, NULL);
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

									match_assert(THIS_FILE, 784, screen_point_counts[value_index]<k_profile_render_history);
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
							rasterizer_debug_linestrip_screenspace(screen_points[value_index], screen_point_counts[value_index], &value->color);
						}
					}
				}
			}
		}
	}
}

#endif

/* ---------- private code */

static long profile_render_find_value(unsigned long identifier)
{
	long found_value_index = NONE;
	long test_value_index;

	match_assert(THIS_FILE, 827, profile_render_globals.submitting);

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
			profile_render_globals.old_value_count--;
		}
		else if (old_value_index != NONE)
		{
			profile_value temp_value = profile_render_globals.values[profile_render_globals.value_count + old_value_index];

			memmove_guarded(new_value + 1, new_value, old_value_index * sizeof(profile_value), profile_render_globals.values, sizeof(profile_render_globals.values));
			*new_value = temp_value;

			profile_render_globals.old_value_count--;
		}
		else
		{
			if (profile_render_globals.old_value_count > 0)
			{
				long room_for_old_values = k_profile_render_value_count - (profile_render_globals.value_count + 1);
				long values_to_move = MIN(profile_render_globals.old_value_count, room_for_old_values);

				if (values_to_move > 0)
				{
					memmove_guarded(new_value + 1, new_value, values_to_move * sizeof(profile_value), profile_render_globals.values, sizeof(profile_render_globals.values));
					profile_render_globals.old_value_count = values_to_move;
				}
			}

			csmemset(new_value, 0, sizeof(*new_value));
			new_value->identifier = identifier;
		}

		found_value_index = new_value_index;
		profile_render_globals.value_count++;
	}

	return found_value_index;
}

static long profile_render_find_existing_value(unsigned long identifier)
{
	long found_value_index = NONE;
	long test_value_index;

	match_assert(THIS_FILE, 908, profile_render_globals.submitting);

	for (test_value_index = 0; test_value_index < profile_render_globals.value_count; test_value_index++)
	{
		if (identifier == profile_render_globals.values[test_value_index].identifier)
		{
			found_value_index = test_value_index;
			break;
		}
	}

	return found_value_index;
}

static void profile_render_build_cumulative_indices(long value_index)
{
	profile_value *value = &profile_render_globals.values[value_index];

	match_assert(THIS_FILE, 927, value_index>=0 && value_index<profile_render_globals.value_count);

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
				match_assert(THIS_FILE, 956, loop_index>=0 && loop_index<profile_render_globals.value_count);
				match_assert(THIS_FILE, 957, loop_index!=value_index);
				loop_index = profile_render_globals.values[loop_index].cumulative_index;
			}
#endif
		}
		else
		{
			match_vwarn(THIS_FILE, 966, false, NULL);
		}
	}
}

#ifndef TAG_BUILD

static real profile_render_get_historical_cumulative_value(long value_index, long history_index, real minimum_value, unsigned long *recursion_bitvector)
{
	profile_value const *value = &profile_render_globals.values[value_index];
	real current_value = 0.0f;

	match_assert(THIS_FILE, 982, value_index>=0 && value_index<profile_render_globals.value_count);

	match_vassert(THIS_FILE, 985, !BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 985, recursion_bitvector), value_index),
		"!BIT_VECTOR_TEST_FLAG(recursion_bitvector, value_index)");
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 986, recursion_bitvector), value_index, true);

	if (history_index < value->history_count)
	{
		long sample_index;

		match_assert(THIS_FILE, 993, value->history_next_index>=0 && value->history_next_index<k_profile_render_history);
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

#endif
