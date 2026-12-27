#ifndef __PANORAMA_FAVORITES_H__
#define __PANORAMA_FAVORITES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/xlive_interface.h"

/* ---------- constants */

enum
{
	k_panorama_favorites_block_count = 2,
	k_maximum_panorama_favorites = 100
};

/* ---------- types */

/* everything from favorite_count on is what Live stores */
struct s_panorama_favorites_block
{
	bool changed;
	unsigned long favorite_count;
	t_xuid favorites[k_maximum_panorama_favorites];
};

/* The favorite servers of the user, a file that Live stores. The assertions name some of the members; the name of the class and those of its functions are ours. */
class c_panorama_favorites
{
public:
	c_panorama_favorites(void);
	void initialize(void);
	void dispose(void);
	void update(void);
	bool start_download(void);
	bool cancel_download(void);
	bool download_pending(void) const;
	bool add_favorite(t_xuid const *new_favorite);
	bool remove_favorite(t_xuid const *ex_favorite);
	bool changed(void) const;
	bool start_upload(void);
	bool cancel_upload(void);
	bool upload_pending(void) const;
	long get_update_number(void) const;
	unsigned long get_favorite_count(void) const;
	bool get_favorite(unsigned long favorite_index, t_xuid *favorite) const;
	bool is_favorite(t_xuid const *server_in_question) const;
	unsigned long get_favorites(t_xuid *favorites, unsigned long maximum_favorite_count) const;

private:
	void download_completed(void);
	void begin_download(void);
	void update_download(void);
	void begin_upload(void);
	void update_upload(void);
	void upload_completed(void);

	void (c_panorama_favorites::*m_state)(void);
	s_xlive_overlapped m_overlapped;
	long m_update_number;
	s_panorama_favorites_block m_favorites_block[k_panorama_favorites_block_count];
	s_panorama_favorites_block *m_pending_favorites_block;
	s_panorama_favorites_block *m_current_favorites_block;
	bool m_valid;
	bool m_download_pending;
	bool m_upload_pending;
	wchar_t m_server_path[k_xlive_maximum_storage_path_length];
	s_xlive_storage_download_results m_download_results;
};

#endif // __PANORAMA_FAVORITES_H__
