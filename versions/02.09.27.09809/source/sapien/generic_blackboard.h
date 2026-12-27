#ifndef __GENERIC_BLACKBOARD_H__
#define __GENERIC_BLACKBOARD_H__
#pragma once

/* ---------- headers */

#include <algorithm>
#include <functional>
#include <iterator>
#include <queue>
#include <set>

#include <boost/bind.hpp>

/* ---------- templates */

template<typename input_iterator, typename output_iterator, typename predicate>
output_iterator copy_if(input_iterator first, input_iterator last, output_iterator result, predicate should_copy)
{
	for (; first != last; ++first)
	{
		if (should_copy(*first))
		{
			*result++ = *first;
		}
	}

	return result;
}

/* ---------- types */

template<typename message_type, typename descriptor_type>
class post_handler
{
public:
	virtual bool can_handle_type(descriptor_type const &descriptor) = 0;
	virtual void process_post(message_type const &message) = 0;
	virtual void cleanup_handler() = 0;
};

template<typename handler_type>
class self_registered_handler_list
{
public:
	typedef std::set<handler_type *> handler_set;

	static handler_set const &update_handler_list(handler_type *handler, bool add);
};

template<typename message_type, typename descriptor_type>
class self_registered_post_handler : public post_handler<message_type, descriptor_type>
{
public:
	self_registered_post_handler()
	{
		self_registered_handler_list<post_handler<message_type, descriptor_type> >::update_handler_list(this, true);
	}

	~self_registered_post_handler()
	{
		self_registered_handler_list<post_handler<message_type, descriptor_type> >::update_handler_list(this, false);
	}
};

template<typename message_type, typename descriptor_type>
class blackboard
{
public:
	virtual void add_handler(post_handler<message_type, descriptor_type> *handler) = 0;
	virtual void remove_handler(post_handler<message_type, descriptor_type> *handler) = 0;
	virtual void set_descriptor(descriptor_type const &descriptor) = 0;
	virtual void clear_descriptor() = 0;
	virtual void post_message(message_type const &message) = 0;
};

template<typename message_type, typename descriptor_type>
class generic_blackboard : public blackboard<message_type, descriptor_type>
{
public:
	typedef post_handler<message_type, descriptor_type> handler_type;
	typedef std::set<handler_type *> handler_set;

	generic_blackboard() :
		processing_messages(false)
	{
	}

	virtual void add_handler(post_handler<message_type, descriptor_type> *handler)
	{
		handlers.insert(handler);
	}

	virtual void remove_handler(post_handler<message_type, descriptor_type> *handler)
	{
		active_handlers.erase(handler);
		handlers.erase(handler);
	}

	virtual void set_descriptor(descriptor_type const &descriptor)
	{
		clear_descriptor();
		copy_if(handlers.begin(), handlers.end(), std::inserter(active_handlers, active_handlers.end()), boost::bind(&handler_type::can_handle_type, _1, descriptor));
	}

	virtual void clear_descriptor()
	{
		std::for_each(active_handlers.begin(), active_handlers.end(), boost::bind(&handler_type::cleanup_handler, _1));
		active_handlers.clear();
	}

	virtual void post_message(message_type const &message)
	{
		messages.push(message);

		if (!processing_messages)
		{
			processing_messages = true;
			process_messages();
			processing_messages = false;
		}
	}

protected:
	virtual void process_messages()
	{
		while (!messages.empty())
		{
			message_type message = messages.front();

			messages.pop();
			std::for_each(active_handlers.begin(), active_handlers.end(), boost::bind(&handler_type::process_post, _1, message));
		}
	}

private:
	bool processing_messages;
	std::queue<message_type> messages;
	handler_set active_handlers;
	handler_set handlers;
};

template<typename message_type, typename descriptor_type>
class self_registered_blackboard : public generic_blackboard<message_type, descriptor_type>
{
public:
	self_registered_blackboard()
	{
		handler_set const &registered_handlers = self_registered_handler_list<handler_type>::update_handler_list(NULL, false);

		std::for_each(registered_handlers.begin(), registered_handlers.end(), boost::bind(&self_registered_blackboard::add_handler, this, _1));
	}
};

#endif // __GENERIC_BLACKBOARD_H__
