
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

command::Topic::Topic(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Topic::~Topic(void) { ; }

/*
 * @name  run
 * @brief Get or change the topic of a channel (RFC 1459 section 4.2.4)
 * @note  TOPIC without text message is a query, with one it is a change:
 *          TOPIC #chan          -> 331 / 332 with the current topic
 *          TOPIC #chan :hello   -> the topic becomes "hello", the change
 *                                  is relayed to every member
 */
s_handler_info	command::Topic::run(void)
{
	// The first parameter is the target channel, the new topic is the
	// trailing text message if there is one
	const std::vector<std::string>	&params = _message.getParameter();
	const std::string				&text = _message.getTextMessage();
	const std::string				&nick = _user.getNickname();

	// TOPIC needs at least the channel name
	if (params.empty() || params[0].empty())
		return (this->_makeReturnInfo(ERR_NEEDMOREPARAMS));

	// find() et pas operator[] : operator[] insererait une entree NULL
	// dans la map pour un channel inexistant
	std::map<std::string, Channel *>::const_iterator	channel_it = _channel_map.find(helper::strToLower(params[0]));
	Channel	*channel = (channel_it == _channel_map.end()) ? NULL : channel_it->second;

	// The channel must exist on the server
	if (!channel)
	{
		_addToBroadcast(_user, err::noSuchChannel(nick, params[0]));
		return (this->_makeReturnInfo(0));
	}
	// The sender must be a member to read or change the topic
	if (!channel->isMember(&_user))
	{
		_addToBroadcast(_user, err::notOnChannel(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}

	// Query: no text message means the client asks for the current topic
	if (text.empty())
	{
		// An empty topic is answered by 331, anything else by 332
		if (channel->getTopic().empty())
			_addToBroadcast(_user, rpl::noTopic(nick, channel->getName()));
		else
			_addToBroadcast(_user, rpl::topic(nick, channel->getName(), channel->getTopic()));
		return (this->_makeReturnInfo(0));
	}


	// If the topic is lock and the
	if (channel->getMode().topicLocked && !channel->isOperator(&_user))
	{
		_addToBroadcast(_user, err::chanOPrivsNeeded(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}

	std::string topic = text;
	// IF the topoc is too long, trim it to get a shorter topic
	if (topic.length() > TOPICLEN)
		topic.resize(TOPICLEN);
	// Apply the new topic
	channel->setTopic(topic);

	// Relay the change to every member of the channel, the same line for
	// everyone, sender included (he is a member too)
	_addToBroadcast(*channel, ":" + helper::prefix(_user) + " TOPIC " + channel->getName() + " :" + channel->getTopic() + "\r\n");

	return (this->_makeReturnInfo(0));
}
