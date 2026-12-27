/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/texture_page.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\memory\\texture_page.cpp"

enum
{
	MAXIMUM_TEXTURE_CHANNELS = 512
};

/* ---------- types */

struct texture_channel
{
	short x;
	short y;
	short height;
};

/* ---------- prototypes */

static void texture_page_verify(texture_page *texture_page);
static bool texture_page_resort(texture_page *texture_page);
static bool qsort_texture_indexes(long index0, long index1, void const *compare_data);

/* ---------- public code */

texture_page *texture_page_new(unsigned long user_data, short page_width, short page_height, short spacing)
{
	struct texture_page *texture_page = (struct texture_page *)match_malloc(THIS_FILE, 29, sizeof(*texture_page));

	match_assert(THIS_FILE, 31, page_width>0 && page_height>0);

	if (texture_page)
	{
		csmemset(texture_page, 0, sizeof(*texture_page));
		texture_page->width = page_width;
		texture_page->height = page_height;
		texture_page->spacing = spacing;
		texture_page->user_data = user_data;
		texture_page->texture_pixel_count = 0;
		texture_page->used_pixel_count = 0;
		texture_page->contains_unsorted_textures = false;
		texture_page->textures = data_new("texture page textures", SHORT_MAX, sizeof(texture_page_texture), 0, THIS_FILE, 45, g_normal_allocation);

		if (texture_page->textures)
		{
			data_make_valid(texture_page->textures);
			texture_page_verify(texture_page);
		}
		else
		{
			texture_page = NULL;
			match_free(THIS_FILE, 55, texture_page);
		}
	}

	return texture_page;
}

void texture_page_delete(texture_page *texture_page)
{
	texture_page_verify(texture_page);
	data_dispose(texture_page->textures, THIS_FILE, 67);
	match_free(THIS_FILE, 68, texture_page);
}

void texture_page_textures_begin(texture_page *texture_page)
{
	texture_page_verify(texture_page);
	match_assert(THIS_FILE, 77, !texture_page->contains_unsorted_textures);
	texture_page->contains_unsorted_textures = true;
}

long texture_page_texture_new(texture_page *texture_page, short width, short height, bool immediate)
{
	long texture_index = NONE;

	texture_page_verify(texture_page);
	match_assert(THIS_FILE, 95, immediate || texture_page->contains_unsorted_textures);

	if (width<=texture_page->width && height<=texture_page->height && width*height + texture_page->texture_pixel_count<texture_page->width*texture_page->height)
	{
		texture_index = datum_new(texture_page->textures);

		if (texture_index!=NONE)
		{
			texture_page_texture *texture = texture_page_texture_get(texture_page, texture_index);

			texture->width = width;
			texture->height = height;
			texture->sorted = !texture_page->contains_unsorted_textures;
			texture_page->texture_pixel_count += width*height;

			if (immediate && !texture_page_resort(texture_page))
			{
				texture_page->texture_pixel_count -= width*height;
				datum_delete(texture_page->textures, texture_index);
				texture_index = NONE;
			}
		}
	}

	return texture_index;
}

void texture_page_texture_delete(texture_page *texture_page, long texture_index)
{
	texture_page_verify(texture_page);
	datum_delete(texture_page->textures, texture_index);
	texture_page_resort(texture_page);
}

void texture_page_textures_cancel(texture_page *texture_page)
{
	texture_page_texture *texture;
	short texture_index;
	bool resort_succeeded;

	texture_page_verify(texture_page);
	match_assert(THIS_FILE, 137, texture_page->contains_unsorted_textures);

	for (texture_index = 0, texture = (texture_page_texture *)texture_page->textures->data; texture_index<texture_page->textures->count; texture_index++, texture++)
	{
		if (texture->identifier && !texture->sorted)
		{
			texture_page->texture_pixel_count -= texture->width*texture->height;
			datum_delete(texture_page->textures, texture_index);
		}
	}

	texture_page->contains_unsorted_textures = false;
	resort_succeeded = texture_page_resort(texture_page);
	match_assert(THIS_FILE, 156, resort_succeeded);
}

bool texture_page_textures_end(texture_page *texture_page)
{
	bool success;
	texture_page_texture *texture;
	short texture_index;

	texture_page_verify(texture_page);
	match_assert(THIS_FILE, 169, texture_page->contains_unsorted_textures);

	success = texture_page_resort(texture_page);

	if (success)
	{
		for (texture_index = 0, texture = (texture_page_texture *)texture_page->textures->data; texture_index<texture_page->textures->count; texture_index++, texture++)
		{
			if (texture->identifier)
			{
				texture->sorted = true;
			}
		}

		texture_page->contains_unsorted_textures = false;
	}

	return success;
}

texture_page_texture *texture_page_texture_get(texture_page *texture_page, long texture_index)
{
	texture_page_verify(texture_page);

	return (texture_page_texture *)datum_get(texture_page->textures, texture_index);
}

bool texture_page_resize(texture_page *texture_page, short width, short height)
{
	short old_width;
	short old_height;
	bool success;

	texture_page_verify(texture_page);

	old_width = texture_page->width;
	old_height = texture_page->height;
	texture_page->width = width;
	texture_page->height = height;

	if (texture_page_resort(texture_page))
	{
		success = true;
	}
	else
	{
		texture_page->width = old_width;
		texture_page->height = old_height;
		texture_page_resort(texture_page);
		success = false;
	}

	return success;
}

real texture_page_fraction_used(texture_page const *texture_page, bool sorted_only)
{
	return (real)(sorted_only ? texture_page->used_pixel_count : texture_page->texture_pixel_count) / (texture_page->width*texture_page->height);
}

/* ---------- private code */

static void texture_page_verify(texture_page *texture_page)
{
	match_assert(THIS_FILE, 261, texture_page);
	match_assert(THIS_FILE, 262, texture_page->width>0 && texture_page->height>0);
	data_verify(texture_page->textures);
}

static bool texture_page_resort(texture_page *texture_page)
{
	long sorted_texture_indexes[SHORT_MAX];
	long sorted_texture_count;
	bool success = true;
	short texture_index;
	texture_page_texture *texture;
	texture_channel channels[MAXIMUM_TEXTURE_CHANNELS];
	short channel_count;
	short spacing;
	short spacing_mask;

	match_assert(THIS_FILE, 292, (texture_page->spacing==0) || (ceiling_power2(texture_page->spacing)==texture_page->spacing));
	texture_page_verify(texture_page);

	sorted_texture_count = 0;

	for (texture_index = 0, texture = (texture_page_texture *)texture_page->textures->data; texture_index<texture_page->textures->count; texture_index++, texture++)
	{
		if (texture->identifier)
		{
			sorted_texture_indexes[sorted_texture_count++] = BUILD_DATUM_INDEX(texture->identifier, texture_index);
		}
	}

	qsort_4byte(sorted_texture_indexes, sorted_texture_count, qsort_texture_indexes, texture_page);

	spacing = sorted_texture_count>1 ? texture_page->spacing : 0;
	spacing_mask = spacing ? ceiling_power2(texture_page->spacing) - 1 : 0;

	texture_page->used_pixel_count = 0;
	channel_count = 1;
	channels[0].x = 0;
	channels[0].y = 0;
	channels[0].height = texture_page->height;

	for (texture_index = 0; texture_index<sorted_texture_count; texture_index++)
	{
		texture_page_texture *texture = texture_page_texture_get(texture_page, sorted_texture_indexes[texture_index]);
		short width = texture->width + 2*spacing;
		short height = texture->height + 2*spacing;
		short channel_index;

		if (width & spacing_mask)
		{
			width = (width & ~spacing_mask) + spacing;
		}

		if (height & spacing_mask)
		{
			height = (height & ~spacing_mask) + spacing;
		}

		for (channel_index = 0; channel_index<channel_count; channel_index++)
		{
			texture_channel *channel = &channels[channel_index];

			if (width<=texture_page->width - channel->x && height<=channel->height)
			{
				break;
			}
		}

		if (channel_index<channel_count)
		{
			texture_channel *channel = &channels[channel_index];
			short remaining_height = channel->height - height;

			texture->x = channel->x + spacing;
			texture->y = channel->y + spacing;

			if (remaining_height)
			{
				texture_channel *new_channel = &channels[channel_count++];

				match_assert(THIS_FILE, 359, channel_count<MAXIMUM_TEXTURE_CHANNELS);
				new_channel->x = channel->x;
				new_channel->y = channel->y + height;
				new_channel->height = remaining_height;
			}

			channel->height = height;
			channel->x += width;
			texture_page->used_pixel_count += width*height;
		}
		else
		{
			success = false;
			break;
		}
	}

	return success;
}

static bool qsort_texture_indexes(long index0, long index1, void const *compare_data)
{
	texture_page *page = (texture_page *)compare_data;

	return texture_page_texture_get(page, index1)->height - texture_page_texture_get(page, index0)->height>0;
}
