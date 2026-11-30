
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/channel/Channel.hpp"
#include "includes/Logging.hpp"
#include "includes/User.hpp"
#include "includes/Message.hpp"
#include "includes/irc.hpp"

#include <string>
#include <vector>

command::Mode::Mode(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Mode::~Mode(void) { ; }
/*
 * @name  run
 * @brief Query or change the mode(s) of a channel or a user
 * @note  The supported channel modes are advertised by 004 / 005:
 *        i (invite only), t (topic locked), k (key), l (limit), o (operator)
 */
s_handler_info	command::Mode::run(void)
{
	// The first parameter is the target: a channel or a nick
	const std::vector<std::string>	&params = _message.getParameter();

	// MODE needs at least a target (RFC 1459 section 4.2.3)
	if (params.empty() || params[0].empty())
	{
		_handler_info.exit_code = ERR_NEEDMOREPARAMS;
		return (_handler_info);
	}

	// TODO: if the target is a channel:
	//  - without mode string it is a query, answer with a 324
	//    RPL_CHANNELMODEIS (rpl::channelModeIs)
	//  - with a mode string, check that the sender is an operator of the
	//    channel, else ERR_CHANOPRIVSNEEDED
	//  - apply the flags with the Channel setters: +i/-i setInviteOnly,
	//    +t/-t setTopicLocked, +k setKey, +l setLimit, +o/-o addOperator
	//    / rmOperator, an unknown letter answers ERR_UNKNOWNMODE
	// TODO: if the target is a nick:
	//  - without mode string answer with a 221 RPL_UMODEIS (rpl::uModeIs)
	//  - a change on another nick answers ERR_USERSDONTMATCH, on our own
	//    nick every flag answers ERR_UMODEUNKNOWNFLAG for now
	(void)_channel_map;

	return (this->_handler_info);
}
