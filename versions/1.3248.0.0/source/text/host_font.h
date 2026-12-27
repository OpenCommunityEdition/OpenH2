#pragma once

#include "cseries/cseries.h"
#include "math/real_math.h"

struct ID3D11ShaderResourceView;

// The host can provide font metrics for the active typeface.
void *shell_get_game_engine(void);
struct s_host_font_character
{
	byte unknown00[8];
	short bitmap_x;
	short bitmap_y;
	short bitmap_width;
	short bitmap_height;
	short bitmap_origin_y;
	short bitmap_origin_x;
	short character_width;
	byte unknown16[2];
	byte texture_index;
	byte unknown19[7];
};

struct s_text_game_engine
{
#define TEXT_ENGINE_SLOT(n) virtual void unknown_##n() = 0
#define TEXT_ENGINE_SLOTS(n) \
	TEXT_ENGINE_SLOT(n##0); TEXT_ENGINE_SLOT(n##1); TEXT_ENGINE_SLOT(n##2); TEXT_ENGINE_SLOT(n##3); TEXT_ENGINE_SLOT(n##4); \
	TEXT_ENGINE_SLOT(n##5); TEXT_ENGINE_SLOT(n##6); TEXT_ENGINE_SLOT(n##7); TEXT_ENGINE_SLOT(n##8); TEXT_ENGINE_SLOT(n##9)
	TEXT_ENGINE_SLOTS(0);
	TEXT_ENGINE_SLOTS(1);
	TEXT_ENGINE_SLOTS(2);
	TEXT_ENGINE_SLOTS(3);
	TEXT_ENGINE_SLOTS(4);
	TEXT_ENGINE_SLOT(50);
	virtual bool get_setting(long index, bool *enabled, long controller) = 0;
	TEXT_ENGINE_SLOT(52);
	TEXT_ENGINE_SLOT(53);
	TEXT_ENGINE_SLOT(54);
	TEXT_ENGINE_SLOT(55);
	TEXT_ENGINE_SLOT(56);
	TEXT_ENGINE_SLOT(57);
	TEXT_ENGINE_SLOT(58);
	TEXT_ENGINE_SLOT(59);
	TEXT_ENGINE_SLOT(60);
	TEXT_ENGINE_SLOT(61);
	virtual bool get_font_character(wchar_t character, s_host_font_character *metrics, long size, real scale, char const *name) = 0;
	virtual ID3D11ShaderResourceView *get_font_texture(long index) = 0;
	TEXT_ENGINE_SLOT(64);
	virtual long get_kerning_pair_offset(wchar_t previous, wchar_t character, long size, real scale, char const *name) = 0;
	TEXT_ENGINE_SLOT(66);
	virtual void get_font_metrics(long size, real scale, char const *name, short *ascending, short *descending) = 0;
#undef TEXT_ENGINE_SLOTS
#undef TEXT_ENGINE_SLOT
};

static_assert(sizeof(s_host_font_character) == 0x20, "host font metrics");

bool font_get_host_character(wchar_t character, s_host_font_character *metrics, real scale);
real draw_string_get_scale(void);
