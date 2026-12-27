#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/system_headers.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/input_devices.h"

#include <wchar.h>
#include <wbemidl.h>
extern "C" int swscanf(wchar_t const *, wchar_t const *, ...);
#undef memset
#undef memcmp
extern "C" void *memset(void *, int, size_t);
extern "C" int memcmp(void const *, void const *, size_t);
inline bool operator==(GUID const &a, GUID const &b)
{
	return memcmp(&a, &b, sizeof(a)) == 0;
}

typedef void (*FARPROC)();
extern "C" __declspec(dllimport) FARPROC GetProcAddress(HMODULE, char const *);
bool shell_has_external_host(void);
bool host_set_controller_vibration(unsigned long user_index, word left, word right, word left_trigger, word right_trigger);
struct s_xinput_vibration
{
	word left_motor_speed;
	word right_motor_speed;
};

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_devices.cpp"

enum
{
	/* the buttons of the state, in the order that xinput gives them */
	_input_device_button_dpad_up = FLAG(0),
	_input_device_button_dpad_down = FLAG(1),
	_input_device_button_dpad_left = FLAG(2),
	_input_device_button_dpad_right = FLAG(3),
	_input_device_button_start = FLAG(4),
	_input_device_button_back = FLAG(5),
	_input_device_button_left_thumb = FLAG(6),
	_input_device_button_right_thumb = FLAG(7),
	_input_device_button_left_shoulder = FLAG(8),
	_input_device_button_right_shoulder = FLAG(9),
	_input_device_button_a = FLAG(12),
	_input_device_button_b = FLAG(13),
	_input_device_button_x = FLAG(14),
	_input_device_button_y = FLAG(15)
};

/* ---------- macros */

#define SAFE_RELEASE(object) \
	if (object) \
	{ \
		(object)->Release(); \
		(object) = NULL; \
	}

/* ---------- types */

typedef unsigned long (WINAPI *xinput_get_state_proc)(unsigned long user_index, input_device_state *state);
typedef unsigned long (WINAPI *xinput_set_state_proc)(unsigned long user_index, s_xinput_vibration *vibration);

/* ---------- globals */

static xinput_get_state_proc g_xinput_get_state = NULL;
static xinput_set_state_proc g_xinput_set_state = NULL;
static HMODULE g_xinput_module = NULL;

IDirectInput8 *dinput_device::m_dinput = NULL;

/* ---------- public code */

xinput_device::xinput_device(unsigned long user_index) :
	m_user_index(user_index),
	m_last_error(ERROR_SUCCESS)
{
	update();
}

void xinput_device::poll()
{
	if (g_xinput_get_state)
	{
		m_last_error = g_xinput_get_state(m_user_index, &m_state);
	}
}

void xinput_device::refresh()
{
	poll();
}

void xinput_device::update()
{
	poll();
}

unsigned long xinput_device::get_state(input_device_state *state)
{
	*state = m_state;

	return m_last_error;
}

void xinput_device::set_vibration(input_device_vibration *vibration)
{
	if (g_xinput_set_state)
	{
		s_xinput_vibration state = { vibration->left_motor_speed, vibration->right_motor_speed };
		g_xinput_set_state(m_user_index, &state);
	}
}

bool xinput_device::load(void)
{
	bool success = false;

	if (!g_xinput_module)
	{
		g_xinput_module = LoadLibraryW(L"xinput9_1_0.dll");

		if (g_xinput_module)
		{
			*(FARPROC *)&g_xinput_get_state = GetProcAddress(g_xinput_module, "XInputGetState");
			*(FARPROC *)&g_xinput_set_state = GetProcAddress(g_xinput_module, "XInputSetState");
			success = g_xinput_get_state && g_xinput_set_state;

			if (!success)
			{
				error(_error_silent, "### ERROR failed to obtain a function pointer from the xinput dll");
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to dynamically load the xinput dll");
		}
	}

	return success;
}

void xinput_device::unload(void)
{
	if (g_xinput_module)
	{
		FreeLibrary(g_xinput_module);
		g_xinput_module = NULL;
		g_xinput_get_state = NULL;
		g_xinput_set_state = NULL;
	}
}

void dinput_device::set_dinput(IDirectInput8 *dinput)
{
	m_dinput = dinput;
}

dinput_device::dinput_device() :
	m_device(NULL),
	m_last_error(ERROR_GEN_FAILURE),
	m_acquired(false),
	m_centered(false),
	m_center_x(0),
	m_center_y(0),
	m_center_z(0),
	m_center_rz(0)
{
}

void dinput_device::open(GUID const &instance_guid)
{
	HRESULT result;

	match_assert(THIS_FILE, 155, m_dinput);

	m_instance_guid = instance_guid;
	result = m_dinput->CreateDevice(m_instance_guid, &m_device, NULL);

	if (SUCCEEDED(result))
	{
		result = m_device->SetDataFormat(&c_dfDIJoystick2);
		m_centered = false;

		if (FAILED(result))
		{
			unacquire();
			m_device->Release();
			m_device = NULL;
		}
	}
	else
	{
		m_device = NULL;
	}
}

dinput_device::~dinput_device()
{
	close();
}

void dinput_device::close()
{
	if (m_device)
	{
		unacquire();
		m_device->Release();
		m_device = NULL;
	}
}

GUID dinput_device::get_instance_guid() const
{
	return m_instance_guid;
}

bool dinput_device::is_open() const
{
	return m_device != NULL;
}

/* gives the joystick the buttons and sticks of an xinput controller */
void dinput_device::update()
{
	HRESULT result = DIERR_GENERIC;

	if (m_device)
	{
		DIJOYSTATE2 state;

		m_device->Poll();
		result = m_device->GetDeviceState(sizeof(state), &state);
		m_last_error = ERROR_GEN_FAILURE;

		switch (result)
		{
		case DI_OK:
			if (!m_centered)
			{
				m_center_x = state.lX;
				m_center_y = state.lY;
				m_center_z = state.lZ;
				m_center_rz = state.lRz;
				m_centered = true;
			}

			m_last_error = ERROR_SUCCESS;
			m_state.left_trigger = state.rgbButtons[6];
			m_state.right_trigger = state.rgbButtons[7];
			m_state.thumb_left_x = (short)PIN(state.lX - m_center_x, -SHORT_MAX, SHORT_MAX);
			m_state.thumb_left_y = -(short)PIN(state.lY - m_center_y, -SHORT_MAX, SHORT_MAX);
			m_state.thumb_right_x = (short)PIN(state.lZ - m_center_z, -SHORT_MAX, SHORT_MAX);
			m_state.thumb_right_y = -(short)PIN(state.lRz - m_center_rz, -SHORT_MAX, SHORT_MAX);
			m_state.buttons =
				(state.rgbButtons[0] ? _input_device_button_x : 0) |
				(state.rgbButtons[1] ? _input_device_button_a : 0) |
				(state.rgbButtons[2] ? _input_device_button_b : 0) |
				(state.rgbButtons[3] ? _input_device_button_y : 0) |
				(state.rgbButtons[4] ? _input_device_button_left_shoulder : 0) |
				(state.rgbButtons[5] ? _input_device_button_right_shoulder : 0) |
				(state.rgbButtons[8] ? _input_device_button_back : 0) |
				(state.rgbButtons[9] ? _input_device_button_start : 0) |
				(state.rgbButtons[10] ? _input_device_button_left_thumb : 0) |
				(state.rgbButtons[11] ? _input_device_button_right_thumb : 0);

			if (state.rgdwPOV[0] != NONE)
			{
				long dpad_loc = 7;

				for (long index = 0; index < 7; index++)
				{
					long lower_bound = index * 4500 + 2250;
					long upper_bound = lower_bound + 4500;

					if (state.rgdwPOV[0] > lower_bound && state.rgdwPOV[0] <= upper_bound)
					{
						dpad_loc = index;
						break;
					}
				}

				match_assert(THIS_FILE, 269, dpad_loc >= 0 && dpad_loc <= 7);

				m_state.buttons |=
					(dpad_loc >= 0 && dpad_loc <= 2 ? _input_device_button_dpad_right : 0) |
					(dpad_loc >= 2 && dpad_loc <= 4 ? _input_device_button_dpad_down : 0) |
					(dpad_loc >= 4 && dpad_loc <= 6 ? _input_device_button_dpad_left : 0) |
					(dpad_loc >= 6 || dpad_loc <= 0 ? _input_device_button_dpad_up : 0);
			}
			break;

		case DIERR_INPUTLOST:
		case DIERR_NOTACQUIRED:
			m_last_error = ERROR_DEVICE_NOT_CONNECTED;
			break;

		default:
			error(_error_silent, "GetDeviceState (dinput joystick) %d", result);
			break;
		}
	}

	if (m_last_error != ERROR_SUCCESS)
	{
		memset(&m_state, 0, sizeof(m_state));
	}
}

unsigned long dinput_device::get_state(input_device_state *state)
{
	if (state)
	{
		*state = m_state;
	}

	return m_last_error;
}

void dinput_device::set_vibration(input_device_vibration *vibration)
{
}

void dinput_device::acquire()
{
	if (m_device)
	{
		m_device->Acquire();
		m_acquired = true;
	}
}

void dinput_device::unacquire()
{
	if (m_device && m_acquired)
	{
		m_device->Unacquire();
		m_acquired = false;
	}
}

dinput_device_enumerator::dinput_device_enumerator(IDirectInput8 *dinput) :
	m_direct_input(dinput),
	m_device_count(0),
	m_checked_product_count(0)
{
	for (long device_index = 0; device_index < NUMBEROF(m_devices); device_index++)
	{
		m_devices[device_index] = NULL;
	}
}

void dinput_device_enumerator::add_device(dinput_device *device)
{
	if (m_device_count < NUMBEROF(m_devices))
	{
		m_devices[m_device_count] = device;
		m_device_count++;
	}
	else
	{
		match_vassert(THIS_FILE, 376, false, "0");
	}
}

bool dinput_device_enumerator::is_xinput_product(GUID const *product_guid)
{
	for (long product_index = 0; product_index < m_checked_product_count; product_index++)
	{
		if (m_checked_products[product_index].product_guid == *product_guid)
		{
			return m_checked_products[product_index].is_xinput;
		}
	}

	IWbemLocator *pIWbemLocator = NULL;
	IEnumWbemClassObject *pEnumDevices = NULL;
	IWbemClassObject *pDevices[20] = { 0 };
	IWbemServices *pIWbemServices = NULL;
	BSTR bstrNamespace = NULL;
	BSTR bstrDeviceID = NULL;
	BSTR bstrClassName = NULL;
	DWORD uReturned = 0;
	bool bIsXinputDevice = false;
	UINT iDevice = 0;
	VARIANT var;
	HRESULT hr;

	hr = CoInitialize(NULL);

	bool bCleanupCOM = SUCCEEDED(hr);

	hr = CoCreateInstance(__uuidof(WbemLocator), NULL, CLSCTX_INPROC_SERVER, __uuidof(IWbemLocator), (LPVOID *)&pIWbemLocator);
	if (FAILED(hr) || pIWbemLocator == NULL)
	{
		goto LCleanup;
	}

	bstrNamespace = SysAllocString(L"\\\\.\\root\\cimv2");
	if (bstrNamespace == NULL)
	{
		goto LCleanup;
	}

	bstrClassName = SysAllocString(L"Win32_PNPEntity");
	if (bstrClassName == NULL)
	{
		goto LCleanup;
	}

	bstrDeviceID = SysAllocString(L"DeviceID");
	if (bstrDeviceID == NULL)
	{
		goto LCleanup;
	}

	hr = pIWbemLocator->ConnectServer(bstrNamespace, NULL, NULL, 0L, 0L, NULL, NULL, &pIWbemServices);
	if (FAILED(hr) || pIWbemServices == NULL)
	{
		goto LCleanup;
	}

	CoSetProxyBlanket(pIWbemServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);

	hr = pIWbemServices->CreateInstanceEnum(bstrClassName, 0, NULL, &pEnumDevices);
	if (FAILED(hr) || pEnumDevices == NULL)
	{
		goto LCleanup;
	}

	for (;;)
	{
		hr = pEnumDevices->Next(10000, 20, pDevices, &uReturned);
		if (FAILED(hr))
		{
			goto LCleanup;
		}

		if (uReturned == 0)
		{
			break;
		}

		for (iDevice = 0; iDevice < uReturned; iDevice++)
		{
			match_assert(THIS_FILE, 459, pDevices[iDevice]);

			hr = pDevices[iDevice]->Get(bstrDeviceID, 0L, &var, NULL, NULL);
			if (SUCCEEDED(hr) && var.vt == VT_BSTR && var.bstrVal != NULL)
			{
				if (wcsstr(var.bstrVal, L"IG_"))
				{
					DWORD dwPid = 0;
					DWORD dwVid = 0;
					WCHAR *strVid = wcsstr(var.bstrVal, L"VID_");

					if (strVid && swscanf(strVid, L"VID_%4X", &dwVid) != 1)
					{
						dwVid = 0;
					}

					WCHAR *strPid = wcsstr(var.bstrVal, L"PID_");

					if (strPid && swscanf(strPid, L"PID_%4X", &dwPid) != 1)
					{
						dwPid = 0;
					}

					DWORD dwVidPid = MAKELONG(dwVid, dwPid);

					if (dwVidPid == product_guid->Data1)
					{
						bIsXinputDevice = true;
						goto LCleanup;
					}
				}
			}

			SAFE_RELEASE(pDevices[iDevice]);
		}
	}

LCleanup:
	if (bstrNamespace)
	{
		SysFreeString(bstrNamespace);
	}

	if (bstrDeviceID)
	{
		SysFreeString(bstrDeviceID);
	}

	if (bstrClassName)
	{
		SysFreeString(bstrClassName);
	}

	for (iDevice = 0; iDevice < 20; iDevice++)
	{
		SAFE_RELEASE(pDevices[iDevice]);
	}

	SAFE_RELEASE(pEnumDevices);
	SAFE_RELEASE(pIWbemLocator);
	SAFE_RELEASE(pIWbemServices);

	if (bCleanupCOM)
	{
		CoUninitialize();
	}

	if (m_checked_product_count >= NUMBEROF(m_checked_products))
	{
		m_checked_product_count = 0;
	}

	m_checked_products[m_checked_product_count].product_guid = *product_guid;
	m_checked_products[m_checked_product_count].is_xinput = bIsXinputDevice;
	m_checked_product_count++;

	return bIsXinputDevice;
}

BOOL CALLBACK dinput_device_enumerate_callback(DIDEVICEINSTANCE const *instance, void *context)
{
	dinput_device_enumerator *dinput_device_enumerator_requesting_callback = (dinput_device_enumerator *)context;

	match_assert(THIS_FILE, 537, dinput_device_enumerator_requesting_callback);

	if (dinput_device_enumerator_requesting_callback)
	{
		return dinput_device_enumerator_requesting_callback->handle_device(instance);
	}
	else
	{
		return DIENUM_STOP;
	}
}

void dinput_device_enumerator::enumerate()
{
	m_direct_input->EnumDevices(DI8DEVCLASS_GAMECTRL, dinput_device_enumerate_callback, this, DIEDFL_ALLDEVICES);
}

bool dinput_device_enumerator::handle_device(DIDEVICEINSTANCE const *instance)
{
	bool device_already_seen = false;
	long closed_device_index = NONE;
	long disconnected_device_index = NONE;

	for (long device_index = 0; device_index < m_device_count; device_index++)
	{
		if (m_devices[device_index]->get_instance_guid() == instance->guidInstance)
		{
			match_assert(THIS_FILE, 563, !device_already_seen);
			device_already_seen = true;

			if (m_devices[device_index]->get_state(NULL) == ERROR_DEVICE_NOT_CONNECTED)
			{
				m_devices[device_index]->open(instance->guidInstance);
				m_devices[device_index]->acquire();
			}
		}
		else if (closed_device_index == NONE && !m_devices[device_index]->is_open())
		{
			closed_device_index = device_index;
		}
		else if (disconnected_device_index == NONE && m_devices[device_index]->get_state(NULL) == ERROR_DEVICE_NOT_CONNECTED)
		{
			disconnected_device_index = device_index;
		}
	}

	if (closed_device_index == NONE && disconnected_device_index != NONE)
	{
		m_devices[disconnected_device_index]->close();
		closed_device_index = disconnected_device_index;
	}

	if (!device_already_seen && closed_device_index != NONE && !is_xinput_product(&instance->guidProduct))
	{
		m_devices[closed_device_index]->open(instance->guidInstance);
		m_devices[closed_device_index]->acquire();
	}

	return true;
}

host_input_device::host_input_device(unsigned long user_index) :
	m_last_error(ERROR_INVALID_HANDLE),
	m_user_index(user_index)
{
}

unsigned long host_input_device::get_state(input_device_state *state)
{
	if (state)
		*state = m_state;

	return m_last_error;
}

void host_input_device::update()
{
	if (shell_has_external_host())
	{
		s_host_input_state const &state = g_host_input_states[m_user_index];
		m_last_error = ERROR_SUCCESS;
		m_state.left_trigger = state.left_trigger;
		m_state.right_trigger = state.right_trigger;
		m_state.thumb_left_x = state.thumb_left_x;
		m_state.thumb_left_y = state.thumb_left_y;
		m_state.thumb_right_x = state.thumb_right_x;
		m_state.thumb_right_y = state.thumb_right_y;
		m_state.buttons = (word)state.buttons;
	}
	else
	{
		m_last_error = ERROR_INVALID_HANDLE;
	}
}

void host_input_device::set_vibration(input_device_vibration *vibration)
{
	host_set_controller_vibration(m_user_index, vibration->left_motor_speed, vibration->right_motor_speed,
		vibration->left_trigger, vibration->right_trigger);
}
