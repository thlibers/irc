
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/Dispatcher.hpp"
#include "includes/Logging.hpp"
#include "includes/Message.hpp"
#include "includes/Server.hpp"
#include "includes/User.hpp"
#include "includes/irc.hpp"

#include <inttypes.h>
#include <stdexcept>
#include <iostream>
#include <string>
#include <vector>
#include <bitset>

/*
 * @name:  Dispatcher
 * @brief: The constructor for the dispatcher
 * @param: A reference to the server who own this dispatcher: every user,
 *         every channel and the connection password are reached through it
 */
Dispatcher::Dispatcher(Server &server) :
			_server(server)
{
	_handler["PASS"]	= &Dispatcher::_handlerPass;
	_handler["NICK"]	= &Dispatcher::_handlerNick;
	_handler["USER"]	= &Dispatcher::_handlerUser;
	_handler["PING"]	= &Dispatcher::_handlerPing;
	_handler["QUIT"]	= &Dispatcher::_handlerQuit;
	_handler["JOIN"]	= &Dispatcher::_handlerJoin;
	_handler["PART"]	= &Dispatcher::_handlerPart;
	_handler["NAMES"]	= &Dispatcher::_handlerNames;
	_handler["MODE"]	= &Dispatcher::_handlerMode;
	_handler["TOPIC"]	= &Dispatcher::_handlerTopic;
	_handler["KICK"]	= &Dispatcher::_handlerKick;
	_handler["CAP"]		= &Dispatcher::_handlerCap;
	_handler["PRIVMSG"]	= &Dispatcher::_handlerPrivmsg;
}
/*
 * @name:  Dispatcher
 * @brief: The destructor for the dispatcher class (do nothing)
 */
Dispatcher::~Dispatcher(void)
{ ; }
/*
 * @name:   isRegistrationCommand
 * @brief:  This function check if the comment sent by the user can be executed
 *          by a non registered client
 * @param:  The command to check
 * @return: true if it is a non registered command, false if it not
 */
static bool isRegistrationCommand(const std::string &cmd)
{
	return (   cmd == "PASS"
			|| cmd == "NICK"
			|| cmd == "USER"
			|| cmd == "CAP"
			|| cmd == "PING"
			|| cmd == "QUIT");
}
/*
 * @name _handlerPass
 * @brief This function is the handler for the PASS command
 * @param The file descriptior associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerPass(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Pass	pass(*usr, msg, this->_server.getPassword(), _handler_info);
	return (pass.run());
}
/*
 * @name _handlerNick
 * @brief This function is the handler for the NICK command
 * @param The file descriptior associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerNick(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Nick	nick(*usr, msg, this->_server.getClients(), _handler_info);
	return (nick.run());
}
/*
 * @name _handlerUser
 * @brief This function is the handler for the USER command
 * @param The file descriptior associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerUser(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::User	user(*usr, msg, _handler_info);
	return (user.run());
}
/*
 * @name _handlerPrivmsg
 * @brief This function is the handler for the PRIVMSG command
 * @param The file descriptior associated with the user
 * @param A Message object who contain the line with every information
 */
// s_handler_info	Dispatcher::_handlerPrivmsg(int fd, const Message &msg)
// {
// 	User	*usr = this->_server.getClients()[fd];
//
// 	command::Privmsg	privmsg(*usr, msg this->_server.getClients());
// 	return (privmsg.run());
// }

s_handler_info	Dispatcher::_handlerPing(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Ping	ping(*usr, msg, _handler_info);
	s_handler_info	rtn_i = ping.run();

	// PONG is the only reply who is not a numeric: it cannot pass through
	// replies::build(). The token came back in the target field, the echo
	// is queued here, where the server is reachable
	if (rtn_i.exit_code == 0)
		this->_server.QueueMessage(fd, err::pong(rtn_i.user.target));
	return (rtn_i);
}

s_handler_info	Dispatcher::_handlerQuit(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Quit	quit(*usr, msg, _handler_info);
	return (quit.run());
}

s_handler_info	Dispatcher::_handlerJoin(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];
	(void)msg; // Shut up

	command::Join	join(*usr, msg, _handler_info, _server.getChannels());
	return (join.run());
}

/*
 * @name _handlerPart
 * @brief This function is the handler for the PART command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerPart(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Part	part(*usr, msg, _handler_info, _server.getChannels());
	return (part.run());
}

/*
 * @name _handlerNames
 * @brief This function is the handler for the NAMES command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerNames(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Names	names(*usr, msg, _handler_info, _server.getChannels());
	return (names.run());
}

/*
 * @name _handlerMode
 * @brief This function is the handler for the MODE command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerMode(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Mode	mode(*usr, msg, _handler_info, _server.getChannels());
	return (mode.run());
}

/*
 * @name _handlerTopic
 * @brief This function is the handler for the TOPIC command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerTopic(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Topic	topic(*usr, msg, _handler_info, _server.getChannels());
	return (topic.run());
}

/*
 * @name _handlerKick
 * @brief This function is the handler for the KICK command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerKick(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Kick	kick(*usr, msg, _handler_info, _server.getChannels());
	return (kick.run());
}

/*
 * @name _handlerCap
 * @brief This function is the handler for the CAP command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerCap(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Cap	cap(*usr, msg, _handler_info);
	return (cap.run());
}

/*
 * @name _handlerCap
 * @brief This function is the handler for the CAP command
 * @param The file descriptor associated with the user
 * @param A Message object who contain the line with every information
 */
s_handler_info	Dispatcher::_handlerPrivmsg(int fd, const Message &msg)
{
	User	*usr = this->_server.getClients()[fd];

	command::Privmsg	privmsg(*usr, msg, _server.getClients(), _server.getChannels(), _handler_info);
	return (privmsg.run());
}

/*
 * @name: _getHandler
 * @brief: This function will search to the correct handler
 * @param: The command name in string
 */
Dispatcher::Handler	Dispatcher::_getHandler(const std::string &cmd)
{
	std::map<std::string, Handler>::const_iterator	it_handler;

	it_handler = this->_handler.find(cmd);
	if (it_handler == _handler.end())
		return (NULL);
	return (it_handler->second);
}
/*
 * @name:   executeCommand
 * @brief:  This function will execute check if the command sent by the user is valid
 * @param:  The fd of the user who have sent the command
 * @param:  The raw string sent by the user
 * @return: The IRC code return by the executed command
 */
void Dispatcher::executeCommand(int user_fd, const std::string &raw_message)
{
	std::map<int, User *>							map = this->_server.getClients();
	// Get the "User" class of the user using the fd who send a command
	std::map<int, User *>::const_iterator			user = map.find(user_fd);
	// The pointer to the handler who is the command to execute
	Handler											handler;

	// Clear every old command buffer
	_handler_info.clear();

	// Improbable case but if an fd doesnt have User object associated
	if (!user->second)
		return;

	// Parse the recieve line using the Message class
	Message msg(raw_message);

	// An empty line (or only spaces) is not a command: RFC 1459 says
	// to stay silent on it, answering a 421 with an empty command name
	// would confuse every client
	if (msg.getCommand().empty())
		return;

	#ifdef DEBUG
	Logging::info() << "Client " << (*user).second->getFd() << " want to execute " << raw_message;
	#endif

	// Append User information and message information on the context struct
	s_handler_info	info(*(*user).second, msg, this->_server.getCreateAt());

	// Seed the shared context with the identity of the sender BEFORE the
	// command runs: the handlers build their replies from this context and
	// the numerics need the nick / username / server date of the sender.
	// Without it every reply would go out with an empty <client> field and
	// clients like irssi would reject the welcome burst
	this->_handler_info.user = info.user;

	// Take the correct handler, if we not found it we query a message
	// to the user and we return
	if ((handler = _getHandler(msg.getCommand())) == NULL)
	{
		_server.QueueMessage(user_fd, replies::build(ERR_UNKNOWNCOMMAND,info));
		return;
	}

	// If a user is unregistered and try to executed a registered command who
	// only work for registerd user
	if ((*user).second->getFlags() != User::REGISTER
		&& !isRegistrationCommand(msg.getCommand()))
	{
		_server.QueueMessage(user_fd, replies::build(ERR_NOTREGISTERED, info));
		return;
	}

	// Execute the command: the handler returns everything build() needs
	info = (this->*(handler))(user_fd, msg);

	// Re setup the date where the server have een started
	info.user.date = this->_server.getCreateAt();

	// If we have to broadcast a message
	if (!info.broadcasts.empty())
	{
		for (t_broadcasts::iterator it = info.broadcasts.begin() ; it < info.broadcasts.end() ; ++it )
		{
			this->_server.QueueMessage(it->target_ptr->getFd(), it->message_to_send);
		}
	}
	// If we have a rpl ou err to write (know it by checking the code that return our command)
	if (info.exit_code > 0)
	{
		this->_server.QueueMessage(user_fd,
								   replies::build(info.exit_code, info));
	}
}
/*
 * @name:   executeCommand
 * @brief:  This function will execute check if the command sent by the user is valid
 * @param:  The fd of the user who have sent the command
 * @param:  The raw string sent by the user
 */
void Dispatcher::executeCommand(int user_fd, const char *raw_message)
{
	const std::string msg = raw_message;
	Dispatcher::executeCommand(user_fd, msg);
}
