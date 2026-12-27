#include "shell/halo_guid.h"

bool s_halo_guid::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && tail() == 0;
}

bool s_halo_guid::IsNotNull() const
{
	return data1 != 0 || data2 != 0 || data3 != 0 || tail() != 0;
}
