#ifndef __ONLINE_LSP_XBOX_H__
#define __ONLINE_LSP_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

#ifdef _XBOX
void online_lsp_initialize(void);
void online_lsp_dispose(void);
#else
inline void online_lsp_initialize(void) {}
inline void online_lsp_dispose(void) {}
#endif
void online_lsp_deactivate(void);
bool online_lsp_service_available(void);
bool online_lsp_is_searching(void);
void online_lsp_search_update(void);
#ifdef _XBOX
bool online_lsp_is_active(void);
#else
inline bool online_lsp_is_active(void)
{
	return false;
}
#endif
void online_lsp_begin_search(void);
dword online_lsp_get_activated_ip_address(void);
dword online_lsp_get_server_count(void);
bool online_lsp_retrieve_and_activate_server(int server_index, dword *ip_address_out);

#endif // __ONLINE_LSP_XBOX_H__
