/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "test/test_xcr.h"
#include "test/xcr.h"

/* ---------- public code */

void test_xcr_monkey_enable(bool setting)
{
	if (setting)
	{
		XCR::xcr.SetComponentStringProperty("monkey", "port", "all", NULL);
		XCR::xcr.SetComponentStringProperty("monkey", "connect", "never", NULL);

		for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
		{
			if (user_interface_controller_get_user_index(controller_index) != NONE)
			{
				char port[] = "_";

				port[0] = (char)(controller_index + '1');

				XCR::xcr.SetComponentStringProperty("monkey", "port", port, NULL);
				XCR::xcr.SetComponentStringProperty("monkey", "connect", "always", NULL);
				XCR::xcr.SetComponentStringProperty("monkey", "freq", "S", "0");
				XCR::xcr.SetComponentStringProperty("monkey", "freq", "Z", "0");
				XCR::xcr.SetComponentStringProperty("monkey", "freq", "K", "0");
			}
		}

		XCR::xcr.SelectComponent("monkey");
	}
	else
	{
		XCR::xcr.SelectComponent("ports");
	}
}
