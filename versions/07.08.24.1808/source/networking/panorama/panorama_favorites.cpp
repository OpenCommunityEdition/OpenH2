/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_favorites.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\networking\\panorama\\panorama_favorites.cpp"

/* ---------- public code */

c_panorama_favorites::c_panorama_favorites(void)
{
	m_state = NULL;
	m_update_number = 0;
	m_valid = false;
	m_download_pending = false;
	m_upload_pending = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));

	for (long i = 0; i < k_panorama_favorites_block_count; i++)
	{
		csmemset(&m_favorites_block[i], 0, sizeof(m_favorites_block[i]));
	}

	m_current_favorites_block = &m_favorites_block[0];
	m_pending_favorites_block = &m_favorites_block[1];
}

void c_panorama_favorites::initialize(void)
{
}

void c_panorama_favorites::dispose(void)
{
	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 43, !m_download_pending);
		cancel_upload();
	}

	if (m_download_pending)
	{
		match_assert(THIS_FILE, 49, !m_upload_pending);
		cancel_download();
	}
}

void c_panorama_favorites::update(void)
{
	if (m_state)
	{
		(this->*m_state)();
	}
}

bool c_panorama_favorites::start_download(void)
{
	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 73, !m_download_pending);
		return false;
	}

	cancel_download();
	NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'start_download'"));
	m_state = &c_panorama_favorites::begin_download;
	m_download_pending = true;

	return true;
}

bool c_panorama_favorites::cancel_download(void)
{
	bool cancelled = false;

	if (m_download_pending)
	{
		match_assert(THIS_FILE, 97, !m_upload_pending);

		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_download_pending = false;
		NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'NONE'"));
		m_state = NULL;
		m_valid = false;
		cancelled = true;
	}

	return cancelled;
}

bool c_panorama_favorites::download_pending(void) const
{
	return m_download_pending;
}

bool c_panorama_favorites::add_favorite(t_xuid const *new_favorite)
{
	unsigned long favorite_count;

	match_assert(THIS_FILE, 129, new_favorite!=NULL);

	favorite_count = m_current_favorites_block->favorite_count;
	if (favorite_count < k_maximum_panorama_favorites && !is_favorite(new_favorite))
	{
		m_current_favorites_block->favorites[favorite_count] = *new_favorite;
		m_current_favorites_block->favorite_count++;
		m_current_favorites_block->changed = true;
		return true;
	}

	return false;
}

bool c_panorama_favorites::remove_favorite(t_xuid const *ex_favorite)
{
	bool removed = false;
	unsigned long favorite_count = m_current_favorites_block->favorite_count;

	match_assert(THIS_FILE, 152, ex_favorite!=NULL);

	for (unsigned long favorite_index = 0; favorite_index < favorite_count; favorite_index++)
	{
		if (m_current_favorites_block->favorites[favorite_index] == *ex_favorite)
		{
			if (favorite_index + 1 < favorite_count)
			{
				m_current_favorites_block->favorites[favorite_index] = m_current_favorites_block->favorites[favorite_count - 1];
			}

			csmemset(&m_current_favorites_block->favorites[favorite_count - 1], 0, sizeof(m_current_favorites_block->favorites[favorite_count - 1]));
			m_current_favorites_block->favorite_count--;
			removed = true;
			m_current_favorites_block->changed = true;
			break;
		}
	}

	return removed;
}

bool c_panorama_favorites::changed(void) const
{
	return m_current_favorites_block->changed || m_pending_favorites_block->changed;
}

bool c_panorama_favorites::start_upload(void)
{
	if (m_download_pending)
	{
		match_assert(THIS_FILE, 208, !m_upload_pending);
		return false;
	}

	match_assert(THIS_FILE, 216, !m_upload_pending);

	cancel_upload();
	NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'start_upload'"));
	m_state = &c_panorama_favorites::begin_upload;
	m_upload_pending = true;

	return true;
}

bool c_panorama_favorites::cancel_upload(void)
{
	bool cancelled = false;

	if (m_upload_pending)
	{
		match_assert(THIS_FILE, 234, !m_download_pending);

		if (xlive_overlapped_is_pending(&m_overlapped))
		{
			XCancelOverlapped(&m_overlapped);
		}

		csmemset(&m_overlapped, 0, sizeof(m_overlapped));
		m_upload_pending = false;
		m_state = NULL;
		NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'NONE'"));
		cancelled = true;
		m_current_favorites_block->changed = m_pending_favorites_block->changed;
	}

	return cancelled;
}

bool c_panorama_favorites::upload_pending(void) const
{
	return m_upload_pending;
}

long c_panorama_favorites::get_update_number(void) const
{
	return m_update_number;
}

/* ---------- private code */

void c_panorama_favorites::download_completed(void)
{
	s_panorama_favorites_block *previous_favorites_block;

	NETWORK_EVENT(_network_event_level_verbose, ("Favorites: downloaded %u bytes", m_download_results.bytes_total));

	previous_favorites_block = m_current_favorites_block;
	m_current_favorites_block = m_pending_favorites_block;
	m_pending_favorites_block = previous_favorites_block;

	match_assert(THIS_FILE, 283, m_download_pending==true);

	m_download_pending = false;
	m_valid = true;
	m_state = NULL;
	NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'NONE'"));
	m_update_number++;
}

/* ---------- public code */

bool c_panorama_favorites::get_favorite(unsigned long favorite_index, t_xuid *favorite) const
{
	bool found = false;

	if (m_valid && favorite_index < m_current_favorites_block->favorite_count)
	{
		*favorite = m_current_favorites_block->favorites[favorite_index];
		found = true;
	}

	return found;
}

bool c_panorama_favorites::is_favorite(t_xuid const *server_in_question) const
{
	bool favorite = false;

	match_assert(THIS_FILE, 319, server_in_question!=NULL);

	if (m_valid)
	{
		for (unsigned long favorite_index = 0; favorite_index < m_current_favorites_block->favorite_count; favorite_index++)
		{
			if (m_current_favorites_block->favorites[favorite_index] == *server_in_question)
			{
				favorite = true;
				break;
			}
		}
	}

	return favorite;
}

/* ---------- private code */

void c_panorama_favorites::begin_download(void)
{
	unsigned long server_path_length = NUMBEROF(m_server_path);
	unsigned long result = XStorageBuildServerPath(0, _xlive_storage_facility_per_user_title, NULL, 0, L"favorites", m_server_path, &server_path_length);

	if (result == ERROR_SUCCESS)
	{
		csmemset(m_pending_favorites_block, 0, sizeof(*m_pending_favorites_block));
		result = XStorageDownloadToMemory(
			0,
			m_server_path,
			sizeof(m_pending_favorites_block->favorite_count) + sizeof(m_pending_favorites_block->favorites),
			&m_pending_favorites_block->favorite_count,
			sizeof(m_download_results),
			&m_download_results,
			&m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_state = &c_panorama_favorites::update_download;
			NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'pending_download'"));
		}
		else
		{
			match_assert(THIS_FILE, 383, result!=ERROR_SUCCESS);
			NETWORK_EVENT(_network_event_level_error, ("Favorites: failed to download favorites from Live: 0x%x", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("Favorites: failed to build server path on download: 0x%x", result));
	}

	if (m_state == &c_panorama_favorites::begin_download)
	{
		cancel_download();
	}
}

void c_panorama_favorites::update_download(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 409, m_download_pending);
	match_assert(THIS_FILE, 410, !m_upload_pending);
	match_assert(THIS_FILE, 411, m_pending_favorites_block != NULL);

	result = XGetOverlappedResult(&m_overlapped, NULL, false);
	switch (result)
	{
	case ERROR_SUCCESS:
		download_completed();
		break;
	case ERROR_IO_INCOMPLETE:
		break;
	default:
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		if (extended_error == k_xlive_result_storage_file_not_found)
		{
			m_pending_favorites_block->favorite_count = 0;
			download_completed();
			cancel_download();
		}
		else if (extended_error == k_xlive_result_insufficient_buffer)
		{
			match_assert(THIS_FILE, 439, false);
			XStorageDelete(0, m_server_path, NULL);
			cancel_download();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("Favorites: async download failed result=0x%08X, extended_error=0x%08X", result, extended_error));
			cancel_download();
		}
		break;
	}
	}
}

void c_panorama_favorites::begin_upload(void)
{
	unsigned long server_path_length = NUMBEROF(m_server_path);
	unsigned long result = XStorageBuildServerPath(0, _xlive_storage_facility_per_user_title, NULL, 0, L"favorites", m_server_path, &server_path_length);

	if (result == ERROR_SUCCESS)
	{
		csmemcpy(m_pending_favorites_block, m_current_favorites_block, sizeof(*m_pending_favorites_block));
		m_current_favorites_block->changed = false;
		result = XStorageUploadFromMemory(
			0,
			m_server_path,
			sizeof(m_pending_favorites_block->favorite_count) + m_pending_favorites_block->favorite_count * sizeof(m_pending_favorites_block->favorites[0]),
			&m_pending_favorites_block->favorite_count,
			&m_overlapped);
		if (result == ERROR_IO_PENDING)
		{
			m_state = &c_panorama_favorites::update_upload;
			NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'pending_upload'"));
		}
		else
		{
			match_assert(THIS_FILE, 495, result!=ERROR_SUCCESS);
			NETWORK_EVENT(_network_event_level_error, ("Favorites: failed to upload favorites from Live: 0x%x", result));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("Favorites: failed to build server path on upload: 0x%x", result));
	}

	if (m_state == &c_panorama_favorites::begin_upload)
	{
		cancel_upload();
	}
}

void c_panorama_favorites::update_upload(void)
{
	unsigned long result;

	match_assert(THIS_FILE, 521, m_upload_pending);
	match_assert(THIS_FILE, 522, !m_download_pending);
	match_assert(THIS_FILE, 523, m_pending_favorites_block != NULL);

	result = XGetOverlappedResult(&m_overlapped, NULL, false);
	switch (result)
	{
	case ERROR_SUCCESS:
		upload_completed();
		break;
	case ERROR_IO_INCOMPLETE:
		break;
	default:
	{
		unsigned long extended_error = XGetOverlappedExtendedError(&m_overlapped);
		if (extended_error == k_xlive_result_no_more_files)
		{
			m_pending_favorites_block->favorite_count = 0;
			upload_completed();
			cancel_upload();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("Favorites: async upload failed result=0x%08X, extended_error=0x%08X", result, extended_error));
			cancel_upload();
		}
		break;
	}
	}
}

void c_panorama_favorites::upload_completed(void)
{
	match_assert(THIS_FILE, 563, m_download_pending==false);

	m_upload_pending = false;
	m_state = NULL;
	NETWORK_EVENT(_network_event_level_verbose, ("Favorites: state changed to 'NONE'"));
	m_pending_favorites_block->changed = false;
	m_update_number++;
}

/* ---------- public code */

unsigned long c_panorama_favorites::get_favorite_count(void) const
{
	return m_valid ? m_current_favorites_block->favorite_count : 0;
}

unsigned long c_panorama_favorites::get_favorites(t_xuid *favorites, unsigned long maximum_favorite_count) const
{
	unsigned long favorite_count = 0;

	if (m_valid)
	{
		if (m_current_favorites_block->favorite_count <= maximum_favorite_count)
		{
			favorite_count = m_current_favorites_block->favorite_count;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("favorites: not all %u favorites returned because input array too small (%u)", m_current_favorites_block->favorite_count, maximum_favorite_count));
			favorite_count = maximum_favorite_count;
		}

		match_vassert(THIS_FILE, 607, favorite_count <= k_maximum_panorama_favorites, "buffer overflow");
		csmemcpy(favorites, m_current_favorites_block->favorites, favorite_count * sizeof(favorites[0]));
	}

	return favorite_count;
}
