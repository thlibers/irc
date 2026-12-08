
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/Channel.hpp"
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

void command::Part::_leaveAChannel(const std::string &channel_name, const std::string &reason_of_leaving)
{
	// find() et pas operator[] : operator[] insererait une entree NULL
	// dans la map pour un channel inexistant
	std::map<std::string, Channel *>::const_iterator	channel_it = _channel_map.find(helper::strToLower(channel_name));
	Channel *channel = (channel_it == _channel_map.end()) ? NULL : channel_it->second;

	// If the channel doesnt exist
	if (!channel)
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " want leave the channel " << channel_name << " but the channel doesnt exist";
		#endif
		_addToBroadcast(_user, err::noSuchChannel(_user.getNickname(), channel_name));
		return;
	}
	// If the user is not part of the channel
	if (!channel->isMember(&_user))
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " want leave the channel " << channel_name << " but he is not part of the channel";
		#endif
		_addToBroadcast(_user, err::notOnChannel(_user.getNickname(), channel_name));
		return;
	}
	// Crafted the line: the channel name is the canonical one, the same
	// echoed by JOIN / KICK, not the case the user happened to type
	std::string line = ":" + helper::prefix(_user) + " PART " + channel->getName();

	// If the user doesnt have specify the reason of why is he leaving
	if (!reason_of_leaving.empty())
		line += " :" + reason_of_leaving;

	// Broadcast to every user on the channel that the guy have leaved
	_addToBroadcast(*channel, line + "\r\n");

	// Remove the user from the channel
	channel->rmMember(&_user);
	_user.removeChannel(channel);
	#ifdef DEBUG
	Logging::info() << "Client " << _user.getFd() << " have leave the channel " << channel_name;
	#endif

	// If the channel is now empty, we delete it
	if (channel->membersNb() == 0)
	{
		#ifdef DEBUG
		Logging::info() << "The channel " << channel_name << " have been deleted";
		#endif
		delete _channel_map[helper::strToLower(channel_name)];
		_channel_map.erase(helper::strToLower(channel_name));
	}
}
/*
 * @name  run
 * @brief Make the user leave one or more channel(s)
 */
s_handler_info	command::Part::run(void)
{
	const std::vector<std::string>	&params = _message.getParameter();
	// The reason is the trailing text after ':' ("PART #chan :brb"),
	// NOT the raw line: building it from the raw line would prepend
	// the whole "PART #chan :" to the reason in the broadcast
	const std::string				&reason_of_leaving = _message.getTextMessage();

	// Check if the user have put a parameter
	if (params.empty() || params[0].empty())
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " doesnt have specify enought parameter";
		#endif
		return (this->_makeReturnInfo(ERR_NEEDMOREPARAMS));
	}

	const std::vector <std::string> channels = helper::split(params[0], ',');
	// Iterate through every channel names provided
	for (size_t i = 0; i < channels.size(); ++i)
		// If the guy have provided empty arguments
		if (!channels[i].empty())
			_leaveAChannel(channels[i], reason_of_leaving);

	return (this->_makeReturnInfo(0));
}
