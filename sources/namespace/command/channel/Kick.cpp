
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/channel/Channel.hpp"
#include "includes/Logging.hpp"
#include "includes/User.hpp"
#include "includes/Message.hpp"
#include "includes/irc.hpp"

#include <map>
#include <string>
#include <vector>

command::Kick::Kick(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Kick::~Kick(void) { ; }

/*
 * @name  run
 * @brief Remove a user from a channel (RFC 1459 section 4.2.8)
 * @note  Only a channel operator can kick. The reason is the trailing text
 *        message, it defaults to the kicker's nickname when omitted. The
 *        KICK line is broadcast before the removal so the kicked user also
 *        receives it (same trick as PART).
 */
s_handler_info	command::Kick::run(void)
{
	const std::vector<std::string>	&params = _message.getParameter();
	const std::string				&nick = _user.getNickname();
	const std::string				&comment = _message.getTextMessage();

	// KICK needs at least a channel name and a target nickname
	if (params.size() < 2 || params[0].empty() || params[1].empty())
		return (this->_makeReturnInfo(ERR_NEEDMOREPARAMS));

	const std::string	&channel_name = params[0];
	const std::string	&target_nick = params[1];

	// Look up with find() and not operator[] so an unknown channel does
	// not leave a NULL entry in the map
	std::map<std::string, Channel *>::iterator	channel_it = _channel_map.find(helper::strToLower(channel_name));
	if (channel_it == _channel_map.end())
	{
		_addToBroadcast(_user, err::noSuchChannel(nick, channel_name));
		return (this->_makeReturnInfo(0));
	}
	Channel	*channel = channel_it->second;

	// The kicker must be a member of the channel
	if (!channel->isMember(&_user))
	{
		_addToBroadcast(_user, err::notOnChannel(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}
	// Only a channel operator can kick someone
	if (!channel->isOperator(&_user))
	{
		_addToBroadcast(_user, err::chanOPrivsNeeded(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}
	// The target must be on the channel
	::User	*target = channel->getMemberByNick(target_nick);
	if (target == NULL || !channel->isMember(target))
	{
		_addToBroadcast(_user, err::userNotInChannel(nick, target_nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}

	// The reason is the trailing text, the kicker's nickname if none
	const std::string	reason = comment.empty() ? nick : comment;

	// Broadcast before the removal so the kicked user receives it too
	_addToBroadcast(*channel, ":" + helper::prefix(_user) + " KICK " + channel->getName() + " " + target->getNickname() + " :" + reason + "\r\n");

	// Remove the target from the channel, and the channel from the target
	channel->rmMember(target);
	target->removeChannel(channel);

	// If the channel is now empty, delete it
	if (channel->membersNb() == 0)
	{
		delete channel_it->second;
		_channel_map.erase(channel_it);
	}

	return (this->_makeReturnInfo(0));
}
