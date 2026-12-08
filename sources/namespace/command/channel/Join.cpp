
#include "includes/irc.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/commands.hpp"
#include "includes/channel/Channel.hpp"
#include "includes/namespace/helper.hpp"
#include <new>
#include <string>
#include <vector>


command::Join::Join(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_vec) :
	ACommand(user, message, handler_info),
	_channel_map(channel_vec)
{ ; }
command::Join::~Join(void)
{ ; }

void command::Join::_joinAChannel(const std::string &channel_name, const std::string &channel_password)
{
	/* The nickname of the user who want join the channel */
	const std::string				&nickname = _user.getNickname();
	/* The object of the channel */
	Channel							*channel;
	/* A vector who contain evert user on the channel */
	std::vector <std::string>		user_list;

	// Detect if the name of the channel provided by the user isnt valid
	if (!helper::isValidChannelName(channel_name))
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " cannot join " << channel_name;
		#endif
		_addToBroadcast(_user, err::noSuchChannel(nickname, channel_name));
		return ;
	}

	channel = NULL;
	// find() et pas operator[] : operator[] insererait une entree NULL
	// dans la map pour un canal inexistant, et avec un nom melangeant les
	// casse (ex "#Alpha") la vraie entree lowercased resterait a cote :
	// le nettoyage effacerait alors la mauvaise cle et laisserait un
	// pointeur dangling -> use-after-free au prochain JOIN
	{
		std::map<std::string, Channel *>::iterator	channel_it = _channel_map.find(helper::strToLower(channel_name));

		if (channel_it != _channel_map.end())
			channel = channel_it->second;
	}
	// If the channel doesnt exist at all
	if (!channel)
	{
		// Create a new Channel object
		channel = new (std::nothrow) Channel(channel_name, &_user);
		// If the allocation fail fallback
		if (!channel)
			return;
		// Add the channel to the map: the key is the lowercased name, the
		// only entry, so that the erase() of the cleanup always matches
		_channel_map[helper::strToLower(channel_name)] = channel;
	}
	// If it exist
	else
	{
		// Get every channel modes
		const t_modes modes = channel->getMode();

		// If the user is already part of the channel
		if (channel->isMember(nickname))
		{
			#ifdef DEBUG
			Logging::info() << "Client " << _user.getFd() << " is already a member of " << channel_name;
			#endif
			return ;
		}
		// If the user have provided the wrong key
		if (!modes.key.empty() && modes.key != channel_password)
		{
			#ifdef DEBUG
			Logging::info() << "Client " << _user.getFd() << " give the wrong key " << channel_password << " for " << channel_name;
			#endif
			return (_addToBroadcast(_user, err::badChannelKey(nickname, channel->getName())));
		}
		// If the channel is configure to be on read-only and the user havent been invited
		if (modes.inviteOnly && !channel->isGuest(&_user))
		{
			#ifdef DEBUG
			Logging::info() << "Client " << _user.getFd() << " havent been invite to " << channel_name;
			#endif
			return (_addToBroadcast(_user, err::inviteOnlyChan(nickname, channel->getName())));
		}
		// If the channel is full of ppl
		if (modes.limit != 0 && channel->membersNb() >= modes.limit)
		{
			#ifdef DEBUG
			Logging::info() << "Client " << _user.getFd() << " want join " << channel_name << " but the channel is full";
			#endif
			return (_addToBroadcast(_user, err::channelIsFull(nickname, channel->getName())));
		}
		// Add the user to the channel
		channel->addMember(&_user);
	}
	#ifdef DEBUG
	Logging::info() << "Client " << _user.getFd() << " have joined " << channel_name;
	#endif
	// Add the channel to the user
	_user.addChannel(channel);
	// Send to the entier channel that the user have joined the channel
	_addToBroadcast(*channel, ":" + helper::prefix(_user) + " JOIN " + channel->getName() + "\r\n");
	// If a topic was set, send it to the user
	if (!channel->getTopic().empty())
		_addToBroadcast(_user, rpl::topic(nickname, channel->getName(), channel->getTopic()));

	// Get the list with every user on the channel
	user_list = channel->getMemberList();
	// Send the name of everyone to the user
	for (size_t i = 0; i < user_list.size(); ++i)
		_addToBroadcast(_user, rpl::namReply(_user.getNickname(), channel->getName(), user_list[i]));

	// Send the EOF message
	_addToBroadcast(_user, rpl::endOfNames(_user.getNickname(), channel->getName()));
}
/*
 * @name  run
 * @brief Allow a user to join on/multiple channel
 */
s_handler_info	command::Join::run(void)
{
	// A reference to the vector with every parameter
	const std::vector<std::string>	&params = this->_message.getParameter();
	// A vector who contain the name of every channel to join
	std::vector<std::string>		channel_name;
	// A vector who contain every password (also called key) of every channel to join
	std::vector<std::string>		channel_password;

	// If the user doesnt have put parameter
	if (params.empty() || params[0].empty())
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " doesnt provided enought params ";
		#endif
		return (this->_makeReturnInfo(ERR_NEEDMOREPARAMS));
	}

	// Put every provided channel name on a std::vector
	const std::vector <std::string> channels = helper::split(params[0], ',');

	// If key(s) was provided
	if (params.size() > 1)
		// Split every key
		channel_password = helper::split(params[1], ',');

	// Iterate through every channel name and try to join it
	for (size_t i = 0; i < channels.size(); ++i)
	{
		// If the channel exist and the user have provided a password
		if (!channels[i].empty() && i < channel_password.size())	// Temp fix, need to find better verif later
			_joinAChannel(channels[i], channel_password[i]);
		// If the channel exist
		else if (!channels[i].empty())
			_joinAChannel(channels[i], "");
	}

	return (this->_makeReturnInfo(0));
}
