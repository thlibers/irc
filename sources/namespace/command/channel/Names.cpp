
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

command::Names::Names(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Names::~Names(void) { ; }
/*
 * @name  run
 * @brief List the member(s) of one or more channel(s)
 * @note  NAMES without parameter lists every visible channel: an empty
 *        parameter list is a valid request, no ERR_NEEDMOREPARAMS here
 */
s_handler_info	command::Names::run(void)
{
	// The optional comma separated channel list
	const std::vector<std::string>	&params = _message.getParameter();

	// TODO: for every requested channel, or every channel of the map if
	// no parameter was given:
	//  - send one 353 RPL_NAMREPLY per channel with the member list,
	//    with the '@' prefix on the operators (Channel::getOperator)
	//  - always follow it with a 366 RPL_ENDOFNAMES, even if the channel
	//    does not exist
	// Both replies are already available in the rpl namespace, use
	// _addToBroadcast to queue them
	(void)params;
	(void)_channel_map;

	return (this->_handler_info);
}
