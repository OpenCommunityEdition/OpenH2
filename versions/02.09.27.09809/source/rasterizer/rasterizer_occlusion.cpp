/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "effects/lens_flare_definitions.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "render/render.h"
#include "tag_files/tag_group_tags.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#ifdef DEBUG
#define k_rasterizer_occlusion_maximum_warnings 1
#else
#define k_rasterizer_occlusion_maximum_warnings 16
#endif

#define THIS_FILE "\\halo2\\source\\rasterizer\\rasterizer_occlusion.cpp"

#define RASTERIZER_OCCLUSION_ENABLED 1

enum
{
	k_rasterizer_occlusion_player_window_index_bits= 2,
	k_rasterizer_occlusion_attachment_type_bits= 3,
	k_rasterizer_occlusion_attachment_index_bits= 12,
	k_rasterizer_occlusion_attachment_subindex_bits= 6,
	k_rasterizer_occlusion_index_bits= 9,

	k_rasterizer_occlusion_index_none= (1<<k_rasterizer_occlusion_index_bits) - 1,
	k_maximum_rasterizer_occlusions= k_rasterizer_occlusion_index_none,

	k_rasterizer_occlusion_user_data_size= 24,

	k_rasterizer_occlusion_d3d_visibility_test_frame_count= 3,
	k_rasterizer_occlusion_d3d_visibility_test_latency= 2,
	k_rasterizer_maximum_d3d_visibility_test_indices= 0x4000,

	k_rasterizer_occlusion_warning_frame_interval= 120
};

/* These belong to lens flares, which fade. */
enum
{
	k_rasterizer_occlusion_fading_attachment_types= FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky)
};

/* ---------- types */

struct s_rasterizer_occlusion_warning_throttle
{
	long warnings_left;
	long last_warning_frame_index;
};

struct s_rasterizer_occlusion
{
	unsigned long first_person:1;
	unsigned long player_window_index:k_rasterizer_occlusion_player_window_index_bits;
	unsigned long type:k_rasterizer_occlusion_attachment_type_bits;
	unsigned long index:k_rasterizer_occlusion_attachment_index_bits;
	unsigned long subindex:k_rasterizer_occlusion_attachment_subindex_bits;
	unsigned long persistent_occlusion:8;

	unsigned long in_use_flag:1;
	unsigned long valid_for_this_frame_flag:1;
	unsigned long user_data_size:5;
	unsigned long child_occlusion_index:k_rasterizer_occlusion_index_bits;
	unsigned long total_pixel_count:16;

	byte user_data[k_rasterizer_occlusion_user_data_size];
	long first_submission_frame_index;
	long last_submission_frame_index;
	long visibility_test_frame_index;
	long visibility_result_frame_index;
	long visible_pixel_count;
	unsigned __int64 visibility_result_timestamp;
	byte unknown40[0x8]; /* 0x40 */
};

struct s_rasterizer_occlusion_globals
{
	bool enabled;
	bool visibility_tests_enabled;
	s_rasterizer_occlusion occlusions[k_maximum_rasterizer_occlusions];
	long occlusion_count;
	c_static_flags<k_maximum_rasterizer_occlusions> d3d_visibility_test_flags[k_rasterizer_occlusion_d3d_visibility_test_frame_count];
	long frame_index_at_last_frame_begin;
	long frame_index_at_last_update[MAXIMUM_PLAYER_WINDOWS];
	long player_window_index;
};

/* ---------- prototypes */

static void rasterizer_occlusion_clear_at_index(long occlusion_index);

/* ---------- globals */

s_rasterizer_occlusion_globals g_rasterizer_occlusion_globals;

static real const k_persistent_occlusion_scale= 256.0f;
static real const k_persistent_occlusion_scale_inverse= 1.0f/(k_persistent_occlusion_scale - 1.0f);

/* ---------- public code */

void rasterizer_occlusion_initialize(
	void)
{
	csmemset(&g_rasterizer_occlusion_globals, 0, sizeof(g_rasterizer_occlusion_globals));
	for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
	{
		rasterizer_occlusion_clear_at_index(occlusion_index);
	}
}

void rasterizer_occlusion_dispose(
	void)
{
}

void rasterizer_occlusion_initialize_for_new_map(
	void)
{
	csmemset(&g_rasterizer_occlusion_globals, 0, sizeof(g_rasterizer_occlusion_globals));
	for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
	{
		rasterizer_occlusion_clear_at_index(occlusion_index);
	}
}

void rasterizer_occlusion_dispose_from_old_map(
	void)
{
}

void rasterizer_occlusion_frame_begin(
	void)
{
	long frame_index= rasterizer_globals.frame_index;

	if (frame_index>=0 &&
		(rasterizer_screenshot_in_progress() && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin ||
		frame_index>g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin ||
		g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin==0))
	{
		for (long occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 223, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));
			occlusion->valid_for_this_frame_flag= false;
		}

		if (RASTERIZER_OCCLUSION_ENABLED)
		{
			g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin= frame_index;
			g_rasterizer_occlusion_globals.enabled= true;
			g_rasterizer_occlusion_globals.visibility_tests_enabled= !rasterizer_screenshot_in_progress();
		}
		else
		{
			g_rasterizer_occlusion_globals.enabled= false;
		}
	}
	else
	{
		g_rasterizer_occlusion_globals.enabled= false;
	}

	g_rasterizer_occlusion_globals.player_window_index= NONE;
}

void rasterizer_occlusion_player_window_begin(
	long player_window_index)
{
	match_assert(THIS_FILE, 254, g_rasterizer_occlusion_globals.player_window_index==NONE);

	if (player_window_index!=NONE)
	{
		if (g_rasterizer_occlusion_globals.enabled && !global_scene_parameters.depth_range)
		{
			match_assert(THIS_FILE, 261, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
			g_rasterizer_occlusion_globals.player_window_index= player_window_index;
		}
		else
		{
			rasterizer_occlusion_clear(NONE, NONE, NONE);
		}
	}
}

void rasterizer_occlusion_player_window_end(
	void)
{
	g_rasterizer_occlusion_globals.player_window_index= NONE;
}

void rasterizer_occlusion_update_visibility_test_results(
	void)
{
	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.visibility_tests_enabled &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE)
	{
		long frame_index= rasterizer_globals.frame_index;
		long player_window_index= g_rasterizer_occlusion_globals.player_window_index;

		match_assert(THIS_FILE, 298, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 299, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
		match_assert(THIS_FILE, 300, player_window_index==g_rasterizer_occlusion_globals.player_window_index);

		if (frame_index>g_rasterizer_occlusion_globals.frame_index_at_last_update[player_window_index])
		{
			long test_frame= (frame_index + 1) % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

			for (long occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
			{
				s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

				match_assert(THIS_FILE, 314, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

				if (player_window_index==occlusion->player_window_index)
				{
					if (occlusion->valid_for_this_frame_flag)
					{
#ifdef _XBOX
						bool done= false;
						bool success= true;
						long visible_pixel_count= 0;
						unsigned __int64 timestamp= 0;

						match_assert(THIS_FILE, 326, occlusion->in_use_flag);

						if (g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].test(occlusion_index))
						{
							long d3d_visibility_test_index= occlusion_index * k_rasterizer_occlusion_d3d_visibility_test_frame_count + test_frame;
							HRESULT hresult= D3D_OK;

							match_assert(THIS_FILE, 333, d3d_visibility_test_index>=0 && d3d_visibility_test_index<k_rasterizer_maximum_d3d_visibility_test_indices);

							if (occlusion->last_submission_frame_index!=frame_index ||
								occlusion->first_submission_frame_index>frame_index - k_rasterizer_occlusion_d3d_visibility_test_latency)
							{
								static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

								if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
								{
									char warning[512];

									throttle.warnings_left--;
									throttle.last_warning_frame_index= rasterizer_globals.frame_index;
									csnzprintf(warning, sizeof(warning), "### WARNING occlusion #%d frame index appears to be wrong when updating visibility test\n"
										"    current frame index= %d\n"
										"    at first submission= %d (should be at least %d behind)\n"
										"    at last submission=  %d (should be the same as current frame index)",
										occlusion_index,
										frame_index,
										occlusion->first_submission_frame_index,
										k_rasterizer_occlusion_d3d_visibility_test_latency,
										occlusion->last_submission_frame_index);
								}
							}
							else
							{
								hresult= D3DDevice::GetVisibilityTestResult(d3d_visibility_test_index, (UINT *)&visible_pixel_count, &timestamp);
							}

							if (hresult!=D3D_OK)
							{
								static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

								if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
								{
									char warning[512];

									throttle.warnings_left--;
									throttle.last_warning_frame_index= rasterizer_globals.frame_index;
									csnzprintf(warning, sizeof(warning), "### WARNING occlusion #%d GetVisibilityTestResult() failed\n"
										"    current frame index= %d\n"
										"    at first submission= %d\n"
										"    at last submission=  %d\n"
										"    D3D HRESULT=         %d%s",
										occlusion_index,
										frame_index,
										occlusion->first_submission_frame_index,
										occlusion->last_submission_frame_index,
										hresult,
										hresult==D3DERR_TESTINCOMPLETE ? " (TESTINCOMPLETE)" : "");
								}

								success= false;
								done= true;
							}
						}
						else
						{
							done= true;
						}

						occlusion->visibility_result_frame_index= frame_index;
						occlusion->visible_pixel_count= visible_pixel_count;
						occlusion->visibility_result_timestamp= timestamp;

						if (done)
						{
							/* keep the previous persistent occlusion */
						}
						else if (occlusion->total_pixel_count>0)
						{
							real visibility= PIN((real)visible_pixel_count / (real)occlusion->total_pixel_count, 0.0f, 1.0f);
							unsigned long persistent_occlusion= (unsigned long)PIN(visibility * k_persistent_occlusion_scale, 0.0f, k_persistent_occlusion_scale - 1.0f);

							if (TEST_FLAG(k_rasterizer_occlusion_fading_attachment_types, occlusion->type) || occlusion->type==_rasterizer_occlusion_attachment_type_lens_flare_inner)
							{
								long *tag_index= (long *)occlusion->user_data;
								bool fade_in_more_quickly= false;
								bool fade_out_more_quickly= false;

								if (occlusion->user_data_size>=k_rasterizer_occlusion_user_data_size && *tag_index!=NONE)
								{
									s_lens_flare_definition *definition= (s_lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, *tag_index);

									fade_in_more_quickly= TEST_FLAG(definition->flags, _lens_flare_fade_in_more_quickly_bit);
									fade_out_more_quickly= TEST_FLAG(definition->flags, _lens_flare_fade_out_more_quickly_bit);
								}

								if (occlusion->persistent_occlusion>persistent_occlusion)
								{
									if (fade_out_more_quickly)
									{
										occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion * 15) >> 4;
									}
									else
									{
										occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion) >> 1;
									}
								}
								else if (occlusion->persistent_occlusion<persistent_occlusion)
								{
									if (fade_in_more_quickly)
									{
										occlusion->persistent_occlusion= (occlusion->persistent_occlusion + persistent_occlusion) >> 1;
									}
									else
									{
										occlusion->persistent_occlusion= (occlusion->persistent_occlusion * 7 + persistent_occlusion) >> 3;
									}
								}
							}
							else
							{
								occlusion->persistent_occlusion= persistent_occlusion;
							}

							if (visible_pixel_count>0)
							{
								occlusion->persistent_occlusion= MAX(1, occlusion->persistent_occlusion);
							}
						}
						else
						{
							occlusion->persistent_occlusion= 0;
						}
#endif
					}
					else
					{
						rasterizer_occlusion_clear_at_index(occlusion_index);
					}
				}
			}

			g_rasterizer_occlusion_globals.frame_index_at_last_update[player_window_index]= frame_index;
		}
		else
		{
			static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

			if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
			{
				char warning[512];

				throttle.warnings_left--;
				throttle.last_warning_frame_index= rasterizer_globals.frame_index;
				csnzprintf(warning, sizeof(warning), "rasterizer_occlusion_update_visibility_test_results() called multiple times in a window");
				error(_error_log, warning);
				data_mine_insert_memory_usage(warning, 0);
			}
		}
	}
}

long rasterizer_occlusion_submit(
	s_rasterizer_occlusion_attachment_info const *attachment,
	void *user_data,
	long user_data_size)
{
	long occlusion_index= NONE;

	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE &&
		!global_window_parameters.is_texture_camera &&
		!global_scene_parameters.depth_range)
	{
		bool found= false;
		long frame_index= rasterizer_globals.frame_index;

		match_assert(THIS_FILE, 535, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 536, attachment);
		match_assert(THIS_FILE, 537, attachment->player_window_index>=0 && attachment->player_window_index<(1<<k_rasterizer_occlusion_player_window_index_bits));
		match_assert(THIS_FILE, 538, attachment->player_window_index==g_rasterizer_occlusion_globals.player_window_index);
		match_assert(THIS_FILE, 539, attachment->type>=0 && attachment->type<k_rasterizer_occlusion_attachment_type_count);
		match_assert(THIS_FILE, 540, attachment->index>=0 && attachment->index<(1<<k_rasterizer_occlusion_attachment_index_bits));
		match_assert(THIS_FILE, 541, attachment->subindex>=0 && attachment->subindex<(1<<k_rasterizer_occlusion_attachment_subindex_bits));
		match_assert(THIS_FILE, 542, user_data || user_data_size==0);
		match_assert(THIS_FILE, 543, user_data_size>=0);

		for (occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 549, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

			if (occlusion->in_use_flag &&
				attachment->first_person==occlusion->first_person &&
				attachment->player_window_index==occlusion->player_window_index &&
				attachment->type==occlusion->type &&
				attachment->index==occlusion->index &&
				attachment->subindex==occlusion->subindex)
			{
				found= true;
				break;
			}
		}

		if (!found)
		{
			for (occlusion_index= 0; occlusion_index<k_maximum_rasterizer_occlusions; occlusion_index++)
			{
				s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

				match_assert(THIS_FILE, 573, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

				if (!occlusion->in_use_flag)
				{
					match_assert(THIS_FILE, 577, !occlusion->valid_for_this_frame_flag);

					rasterizer_occlusion_clear_at_index(occlusion_index);
					occlusion->first_person= attachment->first_person!=0;
					occlusion->player_window_index= attachment->player_window_index;
					occlusion->type= attachment->type;
					occlusion->index= attachment->index;
					occlusion->subindex= attachment->subindex;
					g_rasterizer_occlusion_globals.occlusion_count= MAX(occlusion_index + 1, g_rasterizer_occlusion_globals.occlusion_count);
					occlusion->first_submission_frame_index= frame_index;
					found= true;
					break;
				}
			}
		}

		if (found)
		{
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 603, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

			occlusion->last_submission_frame_index= frame_index;
			if (occlusion->valid_for_this_frame_flag)
			{
				static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

				match_assert(THIS_FILE, 611, occlusion->in_use_flag);

				if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
				{
					char message[512];

					throttle.warnings_left--;
					throttle.last_warning_frame_index= rasterizer_globals.frame_index;
					csnzprintf(message, sizeof(message), "### WARNING same occlusion submitted twice in one frame!\n"
						"    first person=  %s\n"
						"    player window= %d\n"
						"    type=          %d\n"
						"    index=         %d\n"
						"    subindex=      %d\n",
						attachment->first_person ? "TRUE" : "FALSE",
						attachment->player_window_index,
						attachment->type,
						attachment->index,
						attachment->subindex);
				}
			}
			else
			{
				occlusion->valid_for_this_frame_flag= true;
				occlusion->in_use_flag= true;
				occlusion->user_data_size= user_data_size;
				if (user_data_size>0)
				{
					csmemcpy(occlusion->user_data, user_data, user_data_size);
				}
			}
		}
		else
		{
			static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

			if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
			{
				char message[512];

				throttle.warnings_left--;
				throttle.last_warning_frame_index= rasterizer_globals.frame_index;
				csnzprintf(message, sizeof(message), "### WARNING failed to submit occlusion - no empty slots!\n"
					"    first person=  %s\n"
					"    player window= %d\n"
					"    type=          %d\n"
					"    index=         %d\n"
					"    subindex=      %d\n",
					attachment->first_person ? "TRUE" : "FALSE",
					attachment->player_window_index,
					attachment->type,
					attachment->index,
					attachment->subindex);
			}

			occlusion_index= NONE;
		}
	}

	match_assert(THIS_FILE, 688, occlusion_index==NONE || IN_RANGE(occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1));

	return occlusion_index;
}

void rasterizer_occlusion_link(
	long parent_occlusion_index,
	long child_occlusion_index)
{
	if (g_rasterizer_occlusion_globals.enabled && g_rasterizer_occlusion_globals.player_window_index!=NONE)
	{
		if (IN_RANGE(parent_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1) &&
			(IN_RANGE(child_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1) || child_occlusion_index==NONE))
		{
			s_rasterizer_occlusion *parent_occlusion= &g_rasterizer_occlusion_globals.occlusions[parent_occlusion_index];

			match_assert(THIS_FILE, 705, parent_occlusion_index!=k_rasterizer_occlusion_index_none);
			match_assert(THIS_FILE, 706, child_occlusion_index!=k_rasterizer_occlusion_index_none);

			if (child_occlusion_index!=NONE)
			{
				match_assert(THIS_FILE, 710, g_rasterizer_occlusion_globals.occlusions[child_occlusion_index].child_occlusion_index==k_rasterizer_occlusion_index_none);
				parent_occlusion->child_occlusion_index= child_occlusion_index;
			}
			else
			{
				parent_occlusion->child_occlusion_index= k_rasterizer_occlusion_index_none;
			}
		}
	}
}

void rasterizer_occlusion_iterate(
	long player_window_index,
	unsigned long attachment_type_mask,
	long *occlusion_indices,
	long occlusion_index_count,
	bool submit_visibility_tests,
	long (*callback_func)(void const *occlusion_data, void *user_data))
{
	long frame_index= rasterizer_globals.frame_index;

	if (g_rasterizer_occlusion_globals.enabled &&
		g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin==frame_index &&
		g_rasterizer_occlusion_globals.player_window_index!=NONE &&
		g_rasterizer_occlusion_globals.player_window_index==player_window_index)
	{
		long index;
		long test_frame= frame_index % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

		match_assert(THIS_FILE, 745, player_window_index>=0 && player_window_index<MAXIMUM_PLAYER_WINDOWS);
		match_assert(THIS_FILE, 746, VALID_BITS(attachment_type_mask, k_rasterizer_occlusion_attachment_type_count));
		match_assert(THIS_FILE, 747, callback_func);

		if (!occlusion_indices)
		{
			occlusion_index_count= g_rasterizer_occlusion_globals.occlusion_count;
		}

		for (index= 0; index<occlusion_index_count; index++)
		{
			long occlusion_index= occlusion_indices ? occlusion_indices[index] : index;
			s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

			match_assert(THIS_FILE, 759, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));
			match_assert(THIS_FILE, 760, occlusion_index<g_rasterizer_occlusion_globals.occlusion_count);

			if (occlusion->valid_for_this_frame_flag)
			{
				match_assert(THIS_FILE, 764, occlusion->in_use_flag);

				if (player_window_index==occlusion->player_window_index && TEST_FLAG(attachment_type_mask, occlusion->type))
				{
					if (submit_visibility_tests)
					{
#ifdef _XBOX
						long d3d_visibility_test_index= occlusion_index * k_rasterizer_occlusion_d3d_visibility_test_frame_count + test_frame;
						bool skip_submit= false;
						HRESULT hresult= D3D_OK;

						match_assert(THIS_FILE, 776, d3d_visibility_test_index>=0 && d3d_visibility_test_index<k_rasterizer_maximum_d3d_visibility_test_indices);

						if (g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].test(occlusion_index))
						{
							UINT visible_pixel_count= 0;
							ULONGLONG timestamp= 0;

							hresult= D3DDevice::GetVisibilityTestResult(d3d_visibility_test_index, &visible_pixel_count, &timestamp);
							if (hresult!=D3D_OK)
							{
								static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

								if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
								{
									char warning[512];

									throttle.warnings_left--;
									throttle.last_warning_frame_index= rasterizer_globals.frame_index;
									csnzprintf(warning, sizeof(warning), "### WARNING occlusion #%d tried to submit a d3d visibility test while the current one was incomplete\n"
										"    current frame index= %d\n"
										"    at first submission= %d\n"
										"    at last submission=  %d\n"
										"    D3D HRESULT=         %d%s",
										occlusion_index,
										frame_index,
										occlusion->first_submission_frame_index,
										occlusion->last_submission_frame_index,
										hresult,
										hresult==D3DERR_TESTINCOMPLETE ? " (TESTINCOMPLETE)" : "");
								}

								skip_submit= true;
							}
						}

						if (!skip_submit)
						{
							bool d3d_failed_on_begin_visibility_test= false;
							BOOL d3d_failed_on_end_visibility_test= false;
							long total_pixel_count= 0;

							if (occlusion->visibility_test_frame_index>=frame_index)
							{
								static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

								if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
								{
									char warning[512];

									throttle.warnings_left--;
									throttle.last_warning_frame_index= rasterizer_globals.frame_index;
									csnzprintf(warning, sizeof(warning), "### WARNING occlusion #%d frame index appears to be wrong when submitting d3d visibility test\n"
										"(maybe multiple systems are calling into rasterizer_occlusion_iterate()?\n"
										"    current frame index= %d\n"
										"    at first submission= %d\n"
										"    at last submission=  %d\n"
										"    D3D HRESULT=         %d",
										occlusion_index,
										frame_index,
										occlusion->first_submission_frame_index,
										occlusion->last_submission_frame_index,
										hresult);
								}
							}

							if (hresult==D3D_OK)
							{
								hresult= D3DDevice::BeginVisibilityTest();
								if (hresult!=D3D_OK)
								{
									d3d_failed_on_begin_visibility_test= true;
								}
							}

							if (hresult==D3D_OK)
							{
								total_pixel_count= callback_func(occlusion, occlusion->user_data);
								hresult= D3DDevice::EndVisibilityTest(d3d_visibility_test_index);
								if (hresult!=D3D_OK)
								{
									d3d_failed_on_end_visibility_test= true;
								}
							}

							occlusion->visibility_test_frame_index= frame_index;
							occlusion->total_pixel_count= PIN(total_pixel_count, 0, UNSIGNED_SHORT_MAX);

							if (hresult==D3D_OK)
							{
								g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].set(occlusion_index, true);
							}
							else
							{
								static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

								match_assert(THIS_FILE, 890, d3d_failed_on_begin_visibility_test || d3d_failed_on_end_visibility_test);

								if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
								{
									char warning[512];

									throttle.warnings_left--;
									throttle.last_warning_frame_index= rasterizer_globals.frame_index;
									csnzprintf(warning, sizeof(warning), "### WARNING occlusion #%d %sVisibilityTest() failed\n"
										"    current frame index= %d\n"
										"    at first submission= %d\n"
										"    at last submission=  %d\n"
										"    D3D HRESULT=         %d",
										occlusion_index,
										d3d_failed_on_begin_visibility_test ? "Begin" : "End",
										frame_index,
										occlusion->first_submission_frame_index,
										occlusion->last_submission_frame_index,
										hresult);
								}
							}
						}
#endif
					}
					else
					{
						callback_func(occlusion, occlusion->user_data);
					}
				}
			}
		}
	}
}

real rasterizer_occlusion_get_persistent_occlusion_fraction(
	void const *occlusion_data,
	bool ignore_child_occlusion)
{
	s_rasterizer_occlusion const *occlusion= (s_rasterizer_occlusion const *)occlusion_data;
	real occlusion_fraction= 1.0f;

	match_assert(THIS_FILE, 941, occlusion_data);

	if (occlusion->valid_for_this_frame_flag && occlusion->in_use_flag)
	{
		occlusion_fraction= PIN(occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);

		if (!ignore_child_occlusion && occlusion->child_occlusion_index!=k_rasterizer_occlusion_index_none)
		{
			if (IN_RANGE(occlusion->child_occlusion_index, 0, g_rasterizer_occlusion_globals.occlusion_count - 1))
			{
				s_rasterizer_occlusion const *child_occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion->child_occlusion_index];

				if (child_occlusion->child_occlusion_index==k_rasterizer_occlusion_index_none &&
					child_occlusion->player_window_index==occlusion->player_window_index &&
					child_occlusion->valid_for_this_frame_flag &&
					child_occlusion->in_use_flag)
				{
					occlusion_fraction*= PIN(child_occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);
				}
				else
				{
					static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

					if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
					{
						throttle.warnings_left--;
						throttle.last_warning_frame_index= rasterizer_globals.frame_index;
					}
				}
			}
			else
			{
				static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

				if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
				{
					throttle.warnings_left--;
					throttle.last_warning_frame_index= rasterizer_globals.frame_index;
				}
			}
		}
	}
	else
	{
		static s_rasterizer_occlusion_warning_throttle throttle= { k_rasterizer_occlusion_maximum_warnings, 0 };

		if (throttle.warnings_left>0 && throttle.last_warning_frame_index<rasterizer_globals.frame_index - k_rasterizer_occlusion_warning_frame_interval)
		{
			throttle.warnings_left--;
			throttle.last_warning_frame_index= rasterizer_globals.frame_index;
		}
	}

	return occlusion_fraction;
}

long rasterizer_occlusion_get_attachment_type(
	void const *occlusion_data)
{
	s_rasterizer_occlusion const *occlusion= (s_rasterizer_occlusion const *)occlusion_data;

	match_assert(THIS_FILE, 1020, occlusion_data);

	return occlusion->type;
}

bool rasterizer_occlusion_query(
	long occlusion_index,
	s_rasterizer_occlusion_attachment_info *attachment,
	void *user_data,
	long *user_data_size,
	s_rasterizer_occlusion_result *result)
{
	bool success= false;

	if (g_rasterizer_occlusion_globals.enabled)
	{
		long frame_index= rasterizer_globals.frame_index;
		s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

		match_assert(THIS_FILE, 1039, frame_index>=0 && frame_index==g_rasterizer_occlusion_globals.frame_index_at_last_frame_begin);
		match_assert(THIS_FILE, 1040, user_data_size || !user_data);
		match_assert(THIS_FILE, 1041, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

		if (occlusion->valid_for_this_frame_flag)
		{
			match_assert(THIS_FILE, 1045, occlusion->in_use_flag);

			if (attachment)
			{
				attachment->first_person= (occlusion->first_person==1) ? true : false;
				attachment->player_window_index= occlusion->player_window_index;
				attachment->type= occlusion->type;
				attachment->index= occlusion->index;
				attachment->subindex= occlusion->subindex;
			}

			if (user_data)
			{
				match_assert(THIS_FILE, 1058, occlusion->user_data_size<=k_rasterizer_occlusion_user_data_size);
				csmemcpy(user_data, occlusion->user_data, occlusion->user_data_size);
			}

			if (user_data_size)
			{
				*user_data_size= occlusion->user_data_size;
			}

			if (result)
			{
				long test_frame= (frame_index + 1) % k_rasterizer_occlusion_d3d_visibility_test_frame_count;

				result->total_pixel_count= occlusion->total_pixel_count;
				result->persistent_occlusion_fraction= PIN(occlusion->persistent_occlusion * k_persistent_occlusion_scale_inverse, 0.0f, 1.0f);
				result->stale= !g_rasterizer_occlusion_globals.d3d_visibility_test_flags[test_frame].test(occlusion_index);
			}

			success= true;
		}
	}

	if (!success && result)
	{
		result->total_pixel_count= 0;
		result->persistent_occlusion_fraction= 0.0f;
		result->stale= false;
	}

	return success;
}

void rasterizer_occlusion_clear(
	long player_window_index,
	long attachment_type_mask,
	long attachment_index)
{
	for (long occlusion_index= 0; occlusion_index<g_rasterizer_occlusion_globals.occlusion_count; occlusion_index++)
	{
		s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

		match_assert(THIS_FILE, 1105, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

		if ((player_window_index==NONE || player_window_index==occlusion->player_window_index) &&
			/* an original bug: the arguments of TEST_FLAG are the wrong way around */
			(attachment_type_mask==NONE || TEST_FLAG(occlusion->type, attachment_type_mask)) &&
			(attachment_index==NONE || attachment_index==occlusion->index))
		{
			rasterizer_occlusion_clear_at_index(occlusion_index);
		}
	}
}

long rasterizer_occlusion_get_count(
	void)
{
	return g_rasterizer_occlusion_globals.occlusion_count;
}

/* ---------- private code */

static void rasterizer_occlusion_clear_at_index(
	long occlusion_index)
{
	long history_index;
	s_rasterizer_occlusion *occlusion= &g_rasterizer_occlusion_globals.occlusions[occlusion_index];

	match_assert(THIS_FILE, 1133, occlusion_index>=0 && occlusion_index<NUMBEROF(g_rasterizer_occlusion_globals.occlusions));

	for (history_index= 0; history_index<k_rasterizer_occlusion_d3d_visibility_test_frame_count; history_index++)
	{
		g_rasterizer_occlusion_globals.d3d_visibility_test_flags[history_index].set(occlusion_index, false);
	}

	csmemset(occlusion, 0, sizeof(*occlusion));
	occlusion->child_occlusion_index= k_rasterizer_occlusion_index_none;
}
