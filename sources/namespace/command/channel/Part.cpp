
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

command::Part::Part(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Part::~Part(void) { ; }
/*
 * @name  run
 * @brief Make the user leave one or more channel(s)
 */
s_handler_info	command::Part::run(void)
{
	// The first parameter is the comma separated channel list
	const std::vector<std::string>	&params = _message.getParameter();

	// PART needs at least one channel name (RFC 1459 section 4.2.2)
	if (params.empty() || params[0].empty())
	{
		_handler_info.exit_code = ERR_NEEDMOREPARAMS;
		return (_handler_info);
	}

	// TODO: for every channel of the comma separated list:
	//  - check that the channel exists, else ERR_NOSUCHCHANNEL
	//  - check that the sender is a member of it, else ERR_NOTONCHANNEL
	//  - remove the sender from the channel (Channel::rmMember), if the
	//    channel becomes empty delete it from _channel_map
	//  - remove the channel from the sender (User::removeChannel)
	//  - broadcast ":<prefix> PART <channel> :<reason>" to every member,
	//    the reason is the trailing text of the message if there is one
	(void)_channel_map;

	return (this->_handler_info);
}
