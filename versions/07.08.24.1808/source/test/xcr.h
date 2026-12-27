#ifndef __XCR_H__
#define __XCR_H__
#pragma once

/* What the game uses of the Xbox test library's controller robot. */

/* ---------- headers */

#include "cseries/cseries.h"

#include "cseries/system_headers.h"

/* ---------- classes */

namespace XCR
{
	class Result
	{
	public:
		enum ResultCode;

		Result(ResultCode code);

	private:
		ResultCode m_code;
	};

	namespace ControlUnit
	{
		class Core
		{
		public:
			virtual Result SelectComponent(char const *component);
			virtual Result SetComponentStringProperty(char const *component, char const *property, char const *value, char const *parameter);

			void InitDevices(DWORD preallocated_type_count, XDEVICE_PREALLOC_TYPE *preallocated_types);
			BOOL GetDeviceChanges(XPP_DEVICE_TYPE *device_type, DWORD *insertions, DWORD *removals);
			HANDLE InputOpen(XPP_DEVICE_TYPE *device_type, DWORD port, DWORD slot, XINPUT_POLLING_PARAMETERS *polling_parameters);
			void InputClose(HANDLE device);
			DWORD InputGetCapabilities(HANDLE device, XINPUT_CAPABILITIES *capabilities);
			DWORD InputGetState(HANDLE device, XINPUT_STATE *state);
			DWORD InputSetState(HANDLE device, XINPUT_FEEDBACK *feedback);
		};
	}

	extern ControlUnit::Core xcr;
}

/* ---------- macros */

#ifdef DEBUG
/* The robot stands between the game and the controllers. */
#define XInitDevices XCR::xcr.InitDevices
#define XGetDeviceChanges XCR::xcr.GetDeviceChanges
#define XInputOpen XCR::xcr.InputOpen
#define XInputClose XCR::xcr.InputClose
#define XInputGetCapabilities XCR::xcr.InputGetCapabilities
#define XInputGetState XCR::xcr.InputGetState
#define XInputSetState XCR::xcr.InputSetState
#endif

#endif // __XCR_H__
