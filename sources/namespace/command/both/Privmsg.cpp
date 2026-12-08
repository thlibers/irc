
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/channel/Channel.hpp"
#include "includes/Message.hpp"
#include "includes/User.hpp"
#include "includes/irc.hpp"

#include <map>
#include <stdexcept>
#include <string>
#include <vector>

command::Privmsg::Privmsg(::User &user, const ::Message &message, std::map<int, ::User *> &user_map, std::map<std::string, Channel *> &channel_map, s_handler_info &handler_info) :
		ACommand(user, message, handler_info),
		_user_map(user_map),
		_channel_map(channel_map)
{ ; }
command::Privmsg::Privmsg(Privmsg &cpy) :
		ACommand(cpy),
		_user_map(cpy._user_map),
		_channel_map(cpy._channel_map)
{ ; }
command::Privmsg::~Privmsg(void) { ; }

/*
 * @brief: Find a connected user by his nickname, case-insensitively
 * @note:
 *     - RFC 1459 section 1.2: nicknames are case-insensitive, "Abc" and
 *       "abc" are the same user
 * @param: nick, the nickname to look for
 * @param: user_map, the map with every connected user of the server
 * @return: the user found, or NULL if nobody uses this nickname
 */
static ::User	*findUserByNick(const std::string &nick, std::map<int, ::User *> &user_map)
{
	const std::string	upper_nick = helper::strupper(nick);

	for (std::map<int, ::User *>::iterator it = user_map.begin(); it != user_map.end(); ++it)
	{
		if (it->second == NULL)
			continue ;
		if (helper::strupper(it->second->getNickname()) == upper_nick)
			return (it->second);
	}
	return (NULL);
}

/*
 * @brief: Build the PRIVMSG line relayed to the receivers
 * @param: sender, the user who sent the message
 * @param: target, the target the message was sent to (channel or nick)
 * @param: text, the text message itself
 * @return: ":<prefix> PRIVMSG <target> :<text>\r\n"
 */
static std::string	privmsgLine(::User &sender, const std::string &target, const std::string &text)
{
	return (":" + helper::prefix(sender) + " PRIVMSG " + target + " :" + text + "\r\n");
}

/*
 * @name  run
 * @brief Relay a text message to one or more targets, users or channels
 * @note  Every target is independant (RFC 1459 section 4.4.1): the comma
 *        separated list of the first parameter is split here, an error on
 *        one target is answered to the sender and the next targets are
 *        still processed
 */
s_handler_info	command::Privmsg::run(void)
{
	const std::vector<std::string>	&params = _message.getParameter();
	const std::string				&text = _message.getTextMessage();

	if (params.empty())
		return (this->_makeReturnInfo(ERR_NORECIPIENT));
	if (text.empty())
		return (this->_makeReturnInfo(ERR_NOTEXTTOSEND));

	// The targets are the comma separated list of the first parameter
	// ("PRIVMSG #a,#b :hi"): the Message class keeps it whole, the split
	// is the job of every command
	const std::vector<std::string>	targets = helper::split(params[0], ',');

	for (size_t i = 0; i < targets.size(); ++i)
	{
		const std::string	&target = targets[i];

		if (target.empty())
			continue ;

		if (helper::isChannelName(target))
		{
			// A target who starts like a channel but is not a valid
			// channel name is a malformed mask, not an unknown channel
			if (!helper::isValidChannelName(target))
			{
				_addToBroadcast(_user, err::badChanMask(_user.getNickname(), target));
				continue ;
			}
		// The channel must exist on the server
		// find() et pas operator[] : operator[] insererait une entree NULL
		// dans la map pour un channel inexistant
		std::map<std::string, Channel *>::const_iterator	channel_it = _channel_map.find(helper::strToLower(target));
		if (channel_it == _channel_map.end() || channel_it->second == NULL)
		{
			_addToBroadcast(_user, err::noSuchChannel(_user.getNickname(), target));
			continue ;
		}
		Channel	*channel = channel_it->second;
			// The sender can only talk in a channel he has joined
			if (!channel->isMember(&_user))
			{
				_addToBroadcast(_user, err::cannotSendToChan(_user.getNickname(), target));
				continue ;
			}
			// Relay the text message to every member, the sender does
			// not receive his own message back
			_addToBroadcast(*channel, privmsgLine(_user, target, text), &_user);
		}
		else
		{
			// Nickname target: the message can only be delivered to a
			// user who is connected
			::User	*usr = findUserByNick(target, _user_map);

			if (usr == NULL)
				_addToBroadcast(_user, err::noSuchNick(_user.getNickname(), target));
			else
				_addToBroadcast(*usr, privmsgLine(_user, target, text));
		}
	}
	return (this->_makeReturnInfo(0));
}
