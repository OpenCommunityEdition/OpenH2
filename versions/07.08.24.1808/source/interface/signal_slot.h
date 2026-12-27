#ifndef __SIGNAL_SLOT_H__
#define __SIGNAL_SLOT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class _signal;

/* ---------- classes */

class _slot
{
public:
	_slot();
	~_slot();

	_slot *m_previous;
	_slot *m_next;
	_signal *m_signal;
};

class _slot0 : public _slot
{
public:
	virtual void receive() = 0;
};

template<typename t_param0>
class _slot1 : public _slot
{
public:
	virtual void receive(t_param0 const &param0) = 0;
};

template<typename t_param0, typename t_param1>
class _slot2 : public _slot
{
public:
	virtual void receive(t_param0 const &param0, t_param1 const &param1) = 0;
};

template<typename t_class, typename t_param0>
class c_slot1 : public _slot1<t_param0>
{
public:
	c_slot1(t_class *target, void (t_class::*method)(t_param0 const &)) :
		m_target(target),
		m_method(method)
	{
	}

	virtual void receive(t_param0 const &param0)
	{
		(m_target->*m_method)(param0);
	}

private:
	t_class *m_target;
	void (t_class::*m_method)(t_param0 const &);
};

template<typename t_class, typename t_param0, typename t_param1>
class c_slot2 : public _slot2<t_param0, t_param1>
{
public:
	c_slot2(t_class *target, void (t_class::*method)(t_param0 const &, t_param1 const &)) :
		m_target(target),
		m_method(method)
	{
	}

	virtual void receive(t_param0 const &param0, t_param1 const &param1)
	{
		(m_target->*m_method)(param0, param1);
	}

private:
	t_class *m_target;
	void (t_class::*m_method)(t_param0 const &, t_param1 const &);
};

class _signal
{
public:
	_signal();
	~_signal();

	void _connect(_slot *slot);
	void disconnect(_slot *slot);
	void disconnect_all();

	void initialize()
	{
		m_first = NULL;
	}

protected:
	_slot *m_first;
};

class c_signal0 : public _signal
{
public:
	void send()
	{
		for (_slot *slot = m_first; slot != NULL; slot = slot->m_next)
		{
			static_cast<_slot0 *>(slot)->receive();
		}
	}
};

template<typename t_param0>
class c_signal1 : public _signal
{
public:
	void send(t_param0 const &param0)
	{
		for (_slot *slot = m_first; slot != NULL; slot = slot->m_next)
		{
			static_cast<_slot1<t_param0> *>(slot)->receive(param0);
		}
	}
};

template<typename t_param0, typename t_param1>
class c_signal2 : public _signal
{
public:
	void send(t_param0 const &param0, t_param1 const &param1)
	{
		for (_slot *slot = m_first; slot != NULL; slot = slot->m_next)
		{
			static_cast<_slot2<t_param0, t_param1> *>(slot)->receive(param0, param1);
		}
	}
};

/* ---------- public code */

template<typename t_class, typename t_param0>
void connect(c_signal1<t_param0> *signal, c_slot1<t_class, t_param0> *slot)
{
	signal->_connect(slot);
}

template<typename t_class, typename t_param0, typename t_param1>
void connect(c_signal2<t_param0, t_param1> *signal, c_slot2<t_class, t_param0, t_param1> *slot)
{
	signal->_connect(slot);
}

#endif // __SIGNAL_SLOT_H__
