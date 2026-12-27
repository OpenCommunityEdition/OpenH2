#pragma once

#include "cseries/cseries.h"

enum e_mcc_map_id : int;

struct s_halo_guid
{
	unsigned long data1;
	unsigned short data2;
	unsigned short data3;
	byte data4[8];

	constexpr s_halo_guid() : data1(0), data2(0), data3(0), data4{} {}
	explicit s_halo_guid(e_mcc_map_id map_id);

	unsigned __int64 tail() const
	{
		unsigned __int64 value = 0;
		value = (value << 8) | data4[0];
		value = (value << 8) | data4[1];
		value = (value << 8) | data4[2];
		value = (value << 8) | data4[3];
		value = (value << 8) | data4[4];
		value = (value << 8) | data4[5];
		value = (value << 8) | data4[6];
		value = (value << 8) | data4[7];
		return value;
	}

	__declspec(noinline) bool IsNull() const
	{
		return data1 == 0 && data2 == 0 && data3 == 0 && tail() == 0;
	}

	bool IsNotNull() const;
	bool IsBuiltInMapAndInsertionPointPair() const;
	bool is_valid() const;
	bool is_campaign() const;
	bool is_built_in_map_id() const;

	bool is_custom_map() const
	{
		if (data3 == 0x8888 && !tail())
		{
			return false;
		}
		return is_valid();
	}
};

static_assert(sizeof(s_halo_guid) == 16, "s_halo_guid");
extern s_halo_guid const k_empty_campaign_id;
extern s_halo_guid const k_empty_map_id;
extern s_halo_guid g_default_campaign_id;
