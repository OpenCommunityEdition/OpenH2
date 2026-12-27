#ifndef __INPUT_DEVICES_H__
#define __INPUT_DEVICES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>

/* ---------- constants */

enum
{
	k_maximum_dinput_devices = 16,
	k_maximum_checked_dinput_products = 128
};

/* ---------- types */

/* the structures of xinput: there was no header for them where this was written, so the names are ours */

struct input_device_state
{
	unsigned long packet_number;
	word buttons;
	byte left_trigger;
	byte right_trigger;
	short thumb_left_x;
	short thumb_left_y;
	short thumb_right_x;
	short thumb_right_y;
};

struct input_device_vibration
{
	word left_motor_speed;
	word right_motor_speed;
	word left_trigger;
	word right_trigger;
};

/* ---------- classes */

/* Device class names come from RTTI. Member names except m_dinput are inferred. */

class input_device
{
public:
	input_device()
	{
	}

	virtual ~input_device() {}

	virtual void acquire()
	{
	}

	virtual void unacquire()
	{
	}

	virtual void update() = 0;
	virtual unsigned long get_state(input_device_state *state) = 0;
	virtual void set_vibration(input_device_vibration *vibration) = 0;

	virtual void refresh()
	{
	}
};

class xinput_device :
	public input_device
{
public:
	xinput_device(unsigned long user_index);

	virtual void update();
	virtual unsigned long get_state(input_device_state *state);
	virtual void set_vibration(input_device_vibration *vibration);
	virtual void refresh();

	static bool load(void);
	static void unload(void);

private:
	void poll();

	unsigned long m_user_index;
	unsigned long m_last_error;
	input_device_state m_state;
};

class host_input_device :
	public input_device
{
public:
	host_input_device(unsigned long user_index);
	virtual void update();
	virtual unsigned long get_state(input_device_state *state);
	virtual void set_vibration(input_device_vibration *vibration);

private:
	input_device_state m_state;
	unsigned long m_last_error;
	unsigned long m_user_index;
};

class dinput_device :
	public input_device
{
public:
	dinput_device();
	~dinput_device();

	static void set_dinput(IDirectInput8 *dinput);

	void open(GUID const &instance_guid);
	void close();
	GUID get_instance_guid() const;
	bool is_open() const;

	virtual void acquire();
	virtual void unacquire();
	virtual void update();
	virtual unsigned long get_state(input_device_state *state);
	virtual void set_vibration(input_device_vibration *vibration);

private:
	static IDirectInput8 *m_dinput;

	GUID m_instance_guid;
	IDirectInputDevice8 *m_device;
	unsigned long m_last_error;
	input_device_state m_state;
	bool m_acquired;
	bool m_centered;
	long m_center_x;
	long m_center_y;
	long m_center_z;
	long m_center_rz;
};

/* finds the controllers that only DirectInput knows, and gives each of them a dinput_device */
class dinput_device_enumerator
{
public:
	dinput_device_enumerator(IDirectInput8 *dinput);

	void add_device(dinput_device *device);
	void enumerate();
	bool handle_device(DIDEVICEINSTANCE const *instance);

private:
	bool is_xinput_product(GUID const *product_guid);

	struct s_checked_product
	{
		GUID product_guid;
		bool is_xinput;
	};

	IDirectInput8 *m_direct_input;
	dinput_device *m_devices[k_maximum_dinput_devices];
	long m_device_count;
	s_checked_product m_checked_products[k_maximum_checked_dinput_products];
	long m_checked_product_count;
};

struct s_host_input_state
{
	long active_input;
	bool keys[256];
	real mouse_dx;
	real mouse_dy;
	byte unknown10C[8];
	real mouse_dw;
	dword unknown118;
	dword mouse_buttons;
	dword buttons;
	byte left_trigger;
	byte right_trigger;
	short thumb_left_x;
	short thumb_left_y;
	short thumb_right_x;
	short thumb_right_y;
};

extern s_host_input_state g_host_input_states[4];

static_assert(sizeof(s_host_input_state) == 0x130);
static_assert(sizeof(input_device_state) == 0x10);
static_assert(sizeof(input_device_vibration) == 8);
static_assert(sizeof(dinput_device) == 0x48);
static_assert(sizeof(xinput_device) == 0x20);
static_assert(sizeof(host_input_device) == 0x20);
static_assert(sizeof(dinput_device_enumerator) == 0xA90);

#endif // __INPUT_DEVICES_H__
