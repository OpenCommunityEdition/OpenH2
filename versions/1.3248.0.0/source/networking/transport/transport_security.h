#pragma once

#include "cseries/cseries.h"

struct s_transport_secure_identifier
{
	byte data[8];
};

struct s_transport_secure_nonce
{
	byte data[8];
};

struct s_transport_unique_identifier
{
	byte data[8];
};

struct s_transport_secure_address
{
	byte data[8];
};
