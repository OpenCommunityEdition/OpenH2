/* ---------- headers */

#include "game/game_options.h"
#include "interface/user_interface.h"
#include "networking/session/network_session_membership.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "rasterizer/rasterizer_vertex_buffers.h"

/* ---------- compile-time checks */

/* sep27 x86 layouts. Check the containing records as well as the enums. */
static_assert(sizeof(void *) == 4 && sizeof(long) == 4 && sizeof(wchar_t) == 2);
static_assert(k_large_bsp2d_child_index_mask == 0x7FFFFFFF && k_large_bsp3d_child_index_mask == 0x7FFFFFFF);
static_assert(sizeof(rasterizer_vertex_buffer) == 32);
static_assert(__builtin_offsetof(rasterizer_vertex_buffer, local_d3d_vertex_buffer) == 20);
static_assert(sizeof(long double) == 8 && alignof(double) == 8);
static_assert(sizeof(string_id) == 4 && sizeof(e_network_game_hopper) == 4);
static_assert(sizeof(e_user_interface_channel) == 4);
static_assert(sizeof(e_main_menu_entry_point) == 4);
static_assert(sizeof(e_arbitration_status) == 4);
static_assert(sizeof(game_options) == 4376);
static_assert(__builtin_offsetof(game_options, main_menu_entry_point) == 612);
static_assert(sizeof(c_screen_widget_setup_parameters) == 32);
static_assert(__builtin_offsetof(c_screen_widget_setup_parameters, m_channel) == 4);
static_assert(sizeof(s_network_session_peer_properties) == 200);
static_assert(__builtin_offsetof(s_network_session_peer_properties, peer_arbitration_status) == 196);
