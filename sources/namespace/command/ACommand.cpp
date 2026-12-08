
#include "includes/namespace/commands.hpp"
#include "includes/channel/Channel.hpp"
#include <cstddef>

command::ACommand::ACommand(::User &user, const ::Message &message, s_handler_info &handler_info) : _user(user), _message(message), _handler_info(handler_info) { ; }

command::ACommand::~ACommand(void) { ; }

/*
 * @brief: Fill the shared handler context (owned by the dispatcher, every
 *         command holds a reference to it) with the fresh identity of the
 *         sender at the exact moment of the return
 * @param: code, the IRC code to answer, 0 = nothing to send
 * @param: target, the faulty nick / channel when there is one
 * @return: the shared context, ready to be given to replies::build
 */
s_handler_info	command::ACommand::_makeReturnInfo(uint16_t code, const std::string &target) const
{
	// Refresh the identity of the sender at the exact moment of the return:
	// the errors happen before any change, the success is reported after
	// them. The broadcasts are left untouched: they are filled by the
	// commands and cleared once per executeCommand()
	// The server creation date is set once by the dispatcher and must
	// survive the refresh: s_user(_user, _message) does not know it, and
	// 003 needs it
	const std::string	date = this->_handler_info.user.date;

	this->_handler_info.user = s_user(this->_user, this->_message);
	this->_handler_info.user.date = date;

	// Only the code and the target are left
	this->_handler_info.exit_code = code;
	this->_handler_info.user.target = target;
	return (this->_handler_info);
}

/*
 * @name  _addToBroadcast
 * @brief Queue a message for a single user in the shared handler context,
 *        the dispatcher sends it once the command has returned
 * @param target, the User who will recieve the message
 * @param message, the message itself, contain CRLN (\r\n)
 */
void	command::ACommand::_addToBroadcast(::User &target, const std::string &message)
{
	struct s_broadcast	broadcast(target, message);

	this->_handler_info.broadcasts.push_back(broadcast);
}
/*
 * @name  _addToBroadcast
 * @brief Queue the same message for every member of a channel
 * @param target, the Channel whose members will recieve the message
 * @param message, the message itself, contain CRLN (\r\n)
 * @param exclude, a member who will not recieve the message, NULL = nobody
 */
void	command::ACommand::_addToBroadcast(::Channel &target, const std::string &message, const ::User *exclude)
{
	const std::vector< ::User *>	&members = target.getMember();

	for (size_t i = 0; i < members.size(); ++i)
	{
		if (members[i] != exclude)
		{
			struct s_broadcast	broadcast(*members[i], message);
			this->_handler_info.broadcasts.push_back(broadcast);
		}
	}
}
