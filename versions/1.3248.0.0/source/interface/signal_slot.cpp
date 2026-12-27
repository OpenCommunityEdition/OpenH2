#include "mcc/vista.h"

/*
SIGNAL_SLOT.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\signal_slot.cpp"

/* ---------- public code */

_slot::_slot()
{
	m_next = NULL;
	m_previous = NULL;
	m_signal = NULL;
}

_slot::~_slot()
{
	if (m_signal)
	{
		m_signal->disconnect(this);
		m_signal = NULL;
	}
}

_signal::_signal()
{
	initialize();
}

_signal::~_signal()
{
	while (m_first)
	{
		disconnect(m_first);
	}
}

void _signal::_connect(_slot *slot)
{
	match_assert(THIS_FILE, 54, slot);
	match_vassert(THIS_FILE, 55, slot->m_signal == NULL, "cannot connect more than one signal to a slot");
	match_assert(THIS_FILE, 56, slot->m_next == NULL);
	match_assert(THIS_FILE, 57, slot->m_previous == NULL);

	slot->m_signal = this;

	if (!m_first)
	{
		m_first = slot;
	}
	else
	{
		_slot *last = m_first;
		while (last->m_next)
		{
			last = last->m_next;
		}

		last->m_next = slot;
		slot->m_previous = last;
	}
}

void _signal::disconnect(_slot *slot)
{
	match_assert(THIS_FILE, 80, slot);
	match_assert(THIS_FILE, 81, slot->m_signal == this);

	_slot *next = slot->m_next;

	if (slot->m_previous)
	{
		slot->m_previous->m_next = slot->m_next;
	}

	if (slot->m_next)
	{
		slot->m_next->m_previous = slot->m_previous;
	}

	slot->m_next = NULL;
	slot->m_previous = NULL;
	slot->m_signal = NULL;

	if (m_first == slot)
	{
		m_first = next;
	}
}

void _signal::disconnect_all()
{
	while (m_first)
	{
		disconnect(m_first);
	}
}
