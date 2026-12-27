/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "cseries/debug_memory.h"
#include "ime/ime_interface.h"
#include "ime/ime_ui.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_porn_dof.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "scenario/scenario.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

#define THIS_FILE "..\\ime\\ime_interface.cpp"

/* what ImeUiRes.dll has as strings, one number each; the names are ours */
enum
{
	_ime_string_symbol_color = 1,
	_ime_string_symbol_color_off,
	_ime_string_symbol_color_text,
	_ime_string_symbol_height,
	_ime_string_symbol_placement,
	_ime_string_symbol_translucence,
	_ime_string_candidate_color_base,
	_ime_string_candidate_color_border,
	_ime_string_candidate_color_text,
	_ime_string_composition_color_input,
	_ime_string_composition_color_target_converted,
	_ime_string_composition_color_converted,
	_ime_string_composition_color_target_not_converted,
	_ime_string_composition_color_input_error,
	_ime_string_composition_translucence,
	_ime_string_composition_color_text,
	_ime_string_caret_width,
	_ime_string_caret_y_margin
};

enum
{
	k_maximum_resource_string_length = 1024
};

/* ---------- types */

/* the vertices of _rasterizer_vertex_declaration_dynamic_unlit; the name is ours */
struct s_ime_vertex
{
	real_point3d position;
	real_point2d texcoord;
	D3DCOLOR color;
};

/* ---------- prototypes */

/* from xlive.dll, ordinals 5028 and 5029 */
extern "C" long __stdcall XLiveLoadLibraryEx(wchar_t const *module_name, HINSTANCE *module, unsigned long flags);
extern "C" long __stdcall XLiveFreeLibrary(HINSTANCE module);

/* in interface/user_interface.cpp, 0x80c7c6; the name is ours */
bool user_interface_window_is_topmost(e_user_interface_channel channel, e_window_index window_index);

/* ---------- globals */

c_ime_interface *c_ime_interface::m_singleton = NULL;
HINSTANCE c_ime_interface::m_resource_dll = NULL;

/* ---------- private code */

static void *ime_malloc(size_t size)
{
	return debug_malloc(size, 0, THIS_FILE, 17, "imeuilib", NULL, NULL);
}

static void ime_free(void *pointer)
{
	debug_free(pointer, THIS_FILE, 22);
}

static void ime_draw_rectangle(int x1, int y1, int x2, int y2, unsigned long color)
{
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
	global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_clear]);

	real_rectangle2d bounds;
	real half_width = (real)(rasterizer_globals.width / 2);
	real width = (real)rasterizer_globals.width;

	bounds.x0 = (x1 - half_width) * 2.0f / width;
	bounds.x1 = (x2 - half_width) * 2.0f / width;

	real half_height = (real)(rasterizer_globals.height / 2);
	real height = (real)rasterizer_globals.height;

	bounds.y0 = (y1 - half_height) * -2.0f / height;
	bounds.y1 = (y2 - half_height) * -2.0f / height;
	rasterizer_draw_quad(&bounds, 0.0f, color);
}

static void ime_draw_fan(IMEUI_VERTEX const *vertices, unsigned int vertex_count)
{
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, false);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
	global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_clear]);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
	rasterizer_submit_stream_and_declaration_flush();

	s_ime_vertex *screen_vertices = new s_ime_vertex[vertex_count];

	for (unsigned int vertex_index = 0; vertex_index < vertex_count; vertex_index++)
	{
		screen_vertices[vertex_index].color = vertices[vertex_index].color;
		screen_vertices[vertex_index].texcoord.x = vertices[vertex_index].tu;
		screen_vertices[vertex_index].texcoord.y = vertices[vertex_index].tv;
		screen_vertices[vertex_index].position.x = (vertices[vertex_index].sx - rasterizer_globals.width / 2) * 2.0f / (rasterizer_globals.width * vertices[vertex_index].rhw);
		screen_vertices[vertex_index].position.y = (vertices[vertex_index].sy - rasterizer_globals.height / 2) * -2.0f / (rasterizer_globals.height * vertices[vertex_index].rhw);
		screen_vertices[vertex_index].position.z = vertices[vertex_index].sz / vertices[vertex_index].rhw;
	}

	rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, vertex_count - 2, screen_vertices, sizeof(s_ime_vertex));
	delete[] screen_vertices;
}

long c_ime_interface::load_number(unsigned int string_id)
{
	static wchar_t buffer[k_maximum_resource_string_length];

	match_assert(THIS_FILE, 99, m_resource_dll);

	long result = LoadStringW(m_resource_dll, string_id, buffer, sizeof(buffer));

	match_assert(THIS_FILE, 104, result);

	return result ? wcstoul(buffer, NULL, 0) : 0;
}

/* ---------- public code */

c_ime_interface::c_ime_interface(void) :
	m_enabled(false),
	m_active(false),
	m_text_chat(false),
	m_window_index(_console_window),
	m_channel(NONE)
{
	ImeUiCallback_DrawRect = ime_draw_rectangle;
	ImeUiCallback_Malloc = ime_malloc;
	ImeUiCallback_Free = ime_free;
	ImeUiCallback_DrawFans = ime_draw_fan;

	match_assert(THIS_FILE, 127, window_globals.hWnd);

	ImeUi_Initialize(window_globals.hWnd, false);
	ImeUi_ToggleLanguageBar(FALSE);
	m_appearance.symbolFont = &m_font;

	if (!m_resource_dll)
	{
		XLiveLoadLibraryEx(L"ImeUiRes.dll", &m_resource_dll, 0);
	}

	if (m_resource_dll)
	{
		m_appearance.symbolColor = load_number(_ime_string_symbol_color);
		m_appearance.symbolColorOff = load_number(_ime_string_symbol_color_off);
		m_appearance.symbolColorText = load_number(_ime_string_symbol_color_text);
		m_appearance.symbolHeight = (byte)load_number(_ime_string_symbol_height);
		m_appearance.symbolPlacement = (byte)load_number(_ime_string_symbol_placement);
		m_appearance.symbolTranslucence = (byte)load_number(_ime_string_symbol_translucence);
		m_appearance.candColorBase = load_number(_ime_string_candidate_color_base);
		m_appearance.candColorBorder = load_number(_ime_string_candidate_color_border);
		m_appearance.candColorText = load_number(_ime_string_candidate_color_text);
		m_appearance.compColorInput = load_number(_ime_string_composition_color_input);
		m_appearance.compColorTargetConv = load_number(_ime_string_composition_color_target_converted);
		m_appearance.compColorConverted = load_number(_ime_string_composition_color_converted);
		m_appearance.compColorTargetNotConv = load_number(_ime_string_composition_color_target_not_converted);
		m_appearance.compColorInputErr = load_number(_ime_string_composition_color_input_error);
		m_appearance.compTranslucence = (byte)load_number(_ime_string_composition_translucence);
		m_appearance.compColorText = load_number(_ime_string_composition_color_text);
		m_appearance.caretWidth = (byte)load_number(_ime_string_caret_width);
		m_appearance.caretYMargin = (byte)load_number(_ime_string_caret_y_margin);
	}
	else
	{
		match_assert(THIS_FILE, 169, 0 && "ImeUiRes.dll not found");

		m_appearance.symbolColor = 0;
		m_appearance.symbolColorOff = 0x404040;
		m_appearance.symbolColorText = 0xffff0000;
		m_appearance.symbolHeight = 24;
		m_appearance.symbolPlacement = 0;
		m_appearance.symbolTranslucence = 0xa0;
		m_appearance.candColorBase = 0xffffffff;
		m_appearance.candColorBorder = 0xff000000;
		m_appearance.candColorText = 0;
		m_appearance.compColorInput = 0xffff00;
		m_appearance.compColorTargetConv = 0xff;
		m_appearance.compColorConverted = 0xff00;
		m_appearance.compColorTargetNotConv = 0xff0000;
		m_appearance.compColorInputErr = 0xff0000;
		m_appearance.compTranslucence = 0x80;
		m_appearance.compColorText = 0;
		m_appearance.caretWidth = 2;
		m_appearance.caretYMargin = 1;
	}

	ImeUi_SetAppearance(&m_appearance);
	ImeUi_SetScreenDimension(rasterizer_globals.width, rasterizer_globals.height);
	m_singleton = this;
}

c_ime_interface::~c_ime_interface(void)
{
	ImeUi_Uninitialize();
	XLiveFreeLibrary(m_resource_dll);
	m_resource_dll = NULL;

	match_assert(THIS_FILE, 205, m_singleton==this);

	m_singleton = NULL;
}

void c_ime_interface::enable(void)
{
	if (!m_enabled)
	{
		ImeUi_EnableIme(true);
		m_enabled = true;
	}
}

void c_ime_interface::disable(void)
{
	if (m_enabled)
	{
		ImeUi_FinalizeString(false);
		ImeUi_EnableIme(false);
		m_enabled = false;
	}
}

bool c_ime_interface::is_composing(void)
{
	return m_active && m_enabled;
}

bool c_ime_interface::exists(void)
{
	return m_singleton != NULL;
}

void c_ime_interface::update(void)
{
	if (!m_active)
	{
		disable();
		return;
	}

	bool enabled;

	if (m_text_chat)
	{
		enabled = !user_interface_is_active();
	}
	else
	{
		enabled = user_interface_window_is_topmost((e_user_interface_channel)m_channel, (e_window_index)m_window_index);
	}

	if (enabled)
	{
		enable();
	}
	else
	{
		disable();
	}
}

ime_font *c_ime_interface::get_font(void)
{
	return &m_font;
}

c_ime_interface *c_ime_interface::get(void)
{
	return m_singleton;
}

void c_ime_interface::activate(e_user_interface_channel channel, e_window_index window_index)
{
	if (get_current_language() == _language_japanese ||
		get_current_language() == _language_korean ||
		get_current_language() == _language_traditional_chinese)
	{
		m_window_index = window_index;
		m_channel = channel;
		m_text_chat = false;
		m_active = true;
		update();
	}
}

void c_ime_interface::activate_for_text_chat(void)
{
	if (get_current_language() == _language_japanese ||
		get_current_language() == _language_korean ||
		get_current_language() == _language_traditional_chinese)
	{
		m_text_chat = true;
		m_active = true;
		update();
	}
}

void c_ime_interface::deactivate(void)
{
	m_active = false;
	update();
}
