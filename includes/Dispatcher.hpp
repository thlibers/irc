
#pragma once

#include <inttypes.h>
#include <exception>
#include <stdexcept>
#include <vector>
#include <map>

#include "includes/namespace/Replies.hpp"
#include "includes/namespace/commands.hpp"

class User;
class Channel;
class Message;
class Server;

class Dispatcher
{
	private:
		// The server who own this dispatcher: every user, every channel and
		// the connection password are reached through it, and it gives
		// access to QueueMessage to send the numeric replies
		Server	&_server;

		// The shared handler context: cleared at the top of every
		// executeCommand(), written into by the commands through the
		// reference they hold, read back once the handler has returned
		s_handler_info	_handler_info;


		typedef s_handler_info (Dispatcher::*Handler)(int, const Message &);

		std::map<std::string, Handler>	_handler;

		// CONNECTION COMMAND HANDLER
		s_handler_info	_handlerPass(int fd, const Message &msg);
		s_handler_info	_handlerNick(int fd, const Message &msg);
		s_handler_info	_handlerUser(int fd, const Message &msg);

		// MESSAGE COMMAND HANDLER
		s_handler_info	_handlerPrivmsg(int fd, const Message &msg);

		// CAPABILITY NEGOTIATION COMMAND HANDLER
		s_handler_info	_handlerCap(int fd, const Message &msg);

		// KEEP-ALIVE COMMAND HANDLER
		s_handler_info	_handlerPing(int fd, const Message &msg);
		s_handler_info	_handlerQuit(int fd, const Message &msg);
		s_handler_info	_handlerJoin(int fd, const Message &msg);

		// CHANNEL COMMAND HANDLER
		s_handler_info	_handlerPart(int fd, const Message &msg);
		s_handler_info	_handlerNames(int fd, const Message &msg);
		s_handler_info	_handlerMode(int fd, const Message &msg);
		s_handler_info	_handlerTopic(int fd, const Message &msg);
		s_handler_info	_handlerKick(int fd, const Message &msg);

		Dispatcher::Handler		_getHandler(const std::string &cmd);

	public:
		Dispatcher(Server &server);
		~Dispatcher(void);

		void executeCommand(int user_fd, const char *raw_message);
		void executeCommand(int user_fd, const std::string &raw_message);
};
