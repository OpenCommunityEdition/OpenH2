/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/multiplayer_game_hopper_configuration_file.h"
#include "memory/data_compress.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/online/online_bungienet_user_file.h"
#include "networking/online/online_message_of_the_day_file.h"

#include <new>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE ".\\network_storage\\network_storage_files.cpp"

enum
{
	k_network_configuration_version = 35,
	k_multiplayer_hopper_version = 4,
	k_message_of_the_day_version = 1,
	k_bungienet_user_version = 1,

	/* What a compressed file can be larger than its contents. */
	k_compression_overhead = 1024
};

/* ---------- code */

void create_network_configuration_file(char **arguments)
{
	network_configuration_initialize();

	if (!create_network_storage_buffer_file("bin\\xbox_live\\network_storage_files\\network_configuration.dat", k_network_configuration_version,
		&g_network_configuration, sizeof(g_network_configuration)))
	{
		error(_error_category_generic, _error_log, "creation of network configuration file failed. Do you have it checked out?");
	}
}

void create_network_hopper_file(char **arguments)
{
	unsigned long const file_buffer_size = sizeof(s_network_storage_file_header) + sizeof(s_multiplayer_game_config) + k_compression_overhead;
	s_multiplayer_game_config *config_file = new s_multiplayer_game_config;
	byte *file_buffer = new byte[file_buffer_size];
	unsigned long compressed_size;

	multiplayer_game_hopper_file_build_default(config_file);
	compressed_size = 0;

	if (data_compress(config_file, sizeof(s_multiplayer_game_config), file_buffer + sizeof(s_network_storage_file_header),
		&compressed_size, file_buffer_size - sizeof(s_network_storage_file_header)))
	{
		unsigned long output_file_size = compressed_size + sizeof(s_network_storage_file_header);

		match_assert(THIS_FILE, 55, output_file_size<= file_buffer_size);

		if (output_file_size <= k_multiplayer_hopper_storage_buffer_size)
		{
			if (!create_network_storage_buffer_file("bin\\xbox_live\\network_storage_files\\multiplayer_hopper.dat", k_multiplayer_hopper_version,
				(s_network_storage_file_header *)file_buffer, output_file_size))
			{
				error(_error_category_generic, _error_log, "creation of hopper configuration file failed. Do you have it checked out?");
			}
		}
		else
		{
			error(_error_category_generic, _error_log, "Compressed file is too large for the game to download. Current size %i, Max Size %i",
				output_file_size, k_multiplayer_hopper_storage_buffer_size);
		}
	}
	else
	{
		error(_error_category_generic, _error_log, "compression of hopper configuration file failed. Panic!");
	}

	delete config_file;
	delete[] file_buffer;
}

void create_message_of_the_day_file(char **arguments)
{
	unsigned long const file_buffer_size = sizeof(s_network_storage_file_header) + sizeof(s_message_of_the_day) + k_compression_overhead;
	s_message_of_the_day *message_of_the_day = new s_message_of_the_day;
	byte *file_buffer = new byte[file_buffer_size];
	unsigned long compressed_size;

	csmemset(file_buffer, 0, file_buffer_size);
	build_default_message_of_the_day(message_of_the_day);
	compressed_size = 0;

	if (data_compress(message_of_the_day, sizeof(s_message_of_the_day), file_buffer + sizeof(s_network_storage_file_header),
		&compressed_size, file_buffer_size - sizeof(s_network_storage_file_header)))
	{
		unsigned long output_file_size = compressed_size + sizeof(s_network_storage_file_header);

		match_assert(THIS_FILE, 99, output_file_size <= k_motd_download_buffer_max_size);

		if (output_file_size <= k_motd_download_buffer_max_size)
		{
			if (!create_network_storage_buffer_file("bin\\xbox_live\\network_storage_files\\message_of_the_day.dat", k_message_of_the_day_version,
				(s_network_storage_file_header *)file_buffer, output_file_size))
			{
				error(_error_category_generic, _error_log, "creation of message_of_the_day file failed. Do you have it checked out?");
			}
		}
		else
		{
			error(_error_category_generic, _error_log, "File is too large to download. Current size %i, Max Size %i",
				output_file_size, k_motd_download_buffer_max_size);
		}
	}
	else
	{
		error(_error_category_generic, _error_log, "Failed to compress message of the day");
	}

	delete message_of_the_day;
	delete[] file_buffer;
}

void create_bungienet_user_file(char **argv)
{
	long bungienet_user;

	match_assert(THIS_FILE, 131, argv[0]);

	bungienet_user = atoi(argv[0]);
	if (bungienet_user_valid(bungienet_user))
	{
		s_bungienet_user bungienet_user_file;

		csmemset(&bungienet_user_file, 0, sizeof(bungienet_user_file));
		bungienet_user_file.bungienet_user = (e_bungienet_user)bungienet_user;

		if (!create_network_storage_buffer_file("bin\\xbox_live\\network_storage_files\\bungienet_user.dat", k_bungienet_user_version,
			&bungienet_user_file, sizeof(bungienet_user_file)))
		{
			error(_error_category_generic, _error_log, "creation of bungie_net_user_file failed. Do you have it checked out?");
		}
	}
}
