/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "saved_games/player_profile.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_hud_block.cpp"

/* ---------- public code */

c_hud_widget::c_hud_widget(s_hud_block_reference *tag_block) :
	c_user_interface_widget(_widget_type_hud, 0),
	m_tag_block(tag_block),
	m_team_index(NONE)
{
	match_assert(THIS_FILE, 37, m_tag_block!=NULL);
	player_appearance_initialize(&m_player_appearance);
	set_bounds(&m_tag_block->bounds);
	set_animation_index(tag_block->animation_index);
	set_render_depth_bias(tag_block->render_depth_bias);
	if (m_tag_block->bitmap.index != NONE)
	{
		user_interface_precache_bitmaps_from_tag(m_tag_block->bitmap.index);
	}
}

long c_hud_widget::get_intro_animation_delay_milliseconds(void)
{
	return m_tag_block != NULL ?
		m_tag_block->intro_animation_delay_milliseconds :
		c_user_interface_widget::get_intro_animation_delay_milliseconds();
}

void c_hud_widget::update(void)
{
	c_user_interface_widget::update();

	bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(m_tag_block->bitmap.index, m_tag_block->sequence_index);
	if (bitmap != NULL)
	{
		texture_cache_bitmap_precache(bitmap, 0.0f);
	}

	if (m_tag_block->shader.index != NONE)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, m_tag_block->shader.index);
#ifdef _XBOX
		predicted_resources_precache_all(&shader->predicted_resources);
#endif
	}
}

void c_hud_widget::render(rectangle2d const *window_bounds)
{
	if (m_tag_block != NULL && (!TEST_FLAG(m_tag_block->flags, _hud_block_player_rank_bit) || m_player_rank_index != NONE))
	{
		real alpha = get_render_alpha();
		real_rectangle2d tex_coords;
		tex_coords.x0 = tex_coords.y0 = 0.0f;
		tex_coords.x1 = tex_coords.y1 = 1.0f;

		real_rectangle2d real_bounds;
		get_real_projected_bounds(window_bounds, &real_bounds);

#ifdef _XBOX
		rasterizer_shader_submit_initialize();
#endif
		set_global_hud_emblem_player_index(NONE);
		set_global_hud_player_appearance(&m_player_appearance);
		set_global_hud_player_rank_index(m_player_rank_index);

		real_point2d vertices[4];
		set_real_point2d(&vertices[0], real_bounds.x0, real_bounds.y0);
		set_real_point2d(&vertices[1], real_bounds.x1, real_bounds.y0);
		set_real_point2d(&vertices[2], real_bounds.x1, real_bounds.y1);
		set_real_point2d(&vertices[3], real_bounds.x0, real_bounds.y1);

		new_hud_global_shader_data.alpha = alpha;
		new_hud_draw_bitmap_quad(
			vertices,
			m_tag_block->bitmap.index,
			m_tag_block->sequence_index,
			&tex_coords,
			m_tag_block->shader.index);
	}
}

bool c_hud_widget::ignore_for_list_skin_size_calculations(void)
{
	return m_tag_block != NULL ?
		TEST_FLAG(m_tag_block->flags, _hud_block_ignore_for_list_skin_size_calculations_bit) :
		false;
}

void c_hud_widget::set_player_appearance(short team_index, short rank_index, s_player_appearance const *new_player_appearance)
{
	match_assert(THIS_FILE, 129, new_player_appearance);
	m_player_appearance = *new_player_appearance;
	m_team_index = team_index;
	m_player_rank_index = rank_index;
	bool hidden = m_player_rank_index == NONE && m_tag_block != NULL && TEST_FLAG(m_tag_block->flags, _hud_block_player_rank_bit);
	set_visible(!hidden);
}
