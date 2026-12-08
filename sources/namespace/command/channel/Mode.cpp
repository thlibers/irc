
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

bool	command::Mode::isChannelName(const std::string &name)
{
	return (!name.empty() && (name[0] == '#' || name[0] == '&'));
}

//	Un prefixe + au moins un caractere, 50 maximum, sans espace, virgule, ":" ni caractere de controle
bool	command::Mode::isValidChannelName(const std::string &name)
{
	if (!isChannelName(name) || name.size() < 2 || name.size() > 50)
		return (false);
	for (size_t i = 1; i < name.size(); ++i)
	{
		unsigned char c = name[i];
		if (c == ' ' || c == ',' || c == ':' || c < 32 || c == 127)
			return (false);
	}
	return (true);
}

static bool parseLimit(const std::string &str, size_t &limit)
{
	if (str.empty() || str.size() > 9)
		return (false);
	for (size_t i = 0; i < str.size(); ++i)
		if (!std::isdigit(static_cast <unsigned char>(str[i])))
			return (false);
	std::istringstream stream(str);
	stream >> limit;
	return (limit > 0);
}

//	Lettres des modes actifs pour 324 RPL_CHANNELMODEIS, par exemple "+itkl"
static std::string modeString(const Channel &chan)
{
	const t_modes modes = chan.getMode();
	std::string str = "+";

	if (modes.inviteOnly)
		str += 'i';
	if (modes.topicLocked)
		str += 't';
	if (!modes.key.empty())
		str += 'k';
	if (modes.limit != 0)
		str += 'l';
	return (str);
}

//	Arguments des modes actifs, dans le meme ordre que modeString : " cle 10".
//	La key n'est montree qu'aux membres, les autres voient "*"
static std::string modeArgs(const Channel &chan, const User *asker)
{
	const t_modes modes = chan.getMode();
	std::string args;

	if (!modes.key.empty())
		args += " " + (chan.isMember(asker) ? modes.key : std::string("*"));
	if (modes.limit != 0)
	{
		std::ostringstream stream;
		stream << modes.limit;
		args += " " + stream.str();
	}
	return (args);
}

static bool isValidKey(const std::string &key)
{
	return (!key.empty() && key[0] != ':' && key.find_first_of(" ,") == std::string::npos);
}

//	Note un changement pour la ligne MODE finale, par exemple "+it-k"
static void constructMode(std::string &applied, char &lastSign, char sign, char mode)
{
	if (lastSign != sign)
		applied += sign;
	lastSign = sign;
	applied += mode;
}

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
	const std::string				&nick = _user.getNickname();
	Channel							*channel;

	// If the guy doesnt prvide any mode on the parameter
	if (params.empty() || params[0].empty())
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " doesnt provided parameter";
		#endif
		return (this->_makeReturnInfo(ERR_NEEDMOREPARAMS));
	}
	// The first parameter is always the name of the channel, so that we
	// check if the first parameter only contain channel name format
	if (!isChannelName(params[0]))
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " the channel " << params[0] << " doesnt exist";
		#endif
		_addToBroadcast(_user, err::noSuchChannel(nick, params[0]));
		return (this->_makeReturnInfo(0));
	}
	// find() et pas operator[] : operator[] insererait une entree NULL
	// dans la map pour un channel inexistant
	{
		std::map<std::string, Channel *>::const_iterator	channel_it = _channel_map.find(helper::strToLower(params[0]));

		channel = (channel_it == _channel_map.end()) ? NULL : channel_it->second;
	}
	// If the channel doesnt exist
	if (!channel)
	{
		#ifdef DEBUG
		Logging::info() << "Client " << _user.getFd() << " the channel " << params[0] << " doesnt exist";
		#endif
		_addToBroadcast(_user, err::noSuchChannel(nick, params[0]));
		return (this->_makeReturnInfo(0));
	}
	// If the user have only specify the channel name
	if (params.size() == 1)
	{
		_addToBroadcast(_user, rpl::channelModeIs(nick, channel->getName(), modeString(*channel), modeArgs(*channel, &_user)));
		return (this->_makeReturnInfo(0));
	}
	//	Certains clients demandent la liste des bans en rejoignant, sans etre operateurs
	if (params[1] == "b" || params[1] == "+b")
	{
		_addToBroadcast(_user, rpl::endOfBanList(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}
	if (!channel->isOperator(&_user))
	{
		_addToBroadcast(_user, err::chanOPrivsNeeded(nick, channel->getName()));
		return (this->_makeReturnInfo(0));
	}

	const std::string &letters = params[1];
	size_t argIndex = 2;		//	Prochain argument a consommer
	char sign = '+';
	char lastSign = 0;
	std::string applied;		//	Lettres vraiment appliquees : "+it-k"
	std::string appliedArgs;	//	Leurs arguments : " cle bob"

	for (size_t i = 0; i < letters.size(); ++i)
	{
		const char letter = letters[i];
		const bool adding = (sign == '+');
		const t_modes modes = channel->getMode();

		switch (letter)
		{
			default:
				_addToBroadcast(_user, err::unknownMode(nick, letter));
				break;
			case '+': sign = letter; break;
			case '-': sign = letter; break;
			case 'i':
				if (modes.inviteOnly != adding)
				{
					channel->setInviteOnly(adding);
					constructMode(applied, lastSign, sign, letter);
				}
				break;
			case 't':
				if (modes.topicLocked != adding)
				{
					channel->setTopicLocked(adding);
					constructMode(applied, lastSign, sign, letter);
				}
				break;
			case 'k':
				if (adding)
				{
					if (argIndex >= params.size())
					{
						_addToBroadcast(_user, err::needMoreParams(nick, "MODE"));
						continue;
					}
					const std::string &key = params[argIndex++];
					if (!isValidKey(key))
					{
						_addToBroadcast(_user, err::invalidModeParam(nick, channel->getName(), letter, key, "Invalid key"));
						continue;
					}
					channel->setKey(key);
					constructMode(applied, lastSign, sign, letter);
					appliedArgs += " " + key;
				}
				else
				{
					//	"-k" s'ecrit avec ou sans la key : on consomme l'argument s'il y en a un
					if (argIndex < params.size())
						++argIndex;
					if (!modes.key.empty())
					{
						channel->setKey("");
						constructMode(applied, lastSign, sign, letter);
						appliedArgs += " *";
					}
				}
				break;
			case 'l':
				if (adding)
				{
					size_t limit = 0;
					if (argIndex >= params.size())
					{
						_addToBroadcast(_user, err::needMoreParams(nick, "MODE"));
						continue ;
					}
					const std::string &arg = params[argIndex++];
					if (!parseLimit(arg, limit))
					{
						_addToBroadcast(_user, err::invalidModeParam(nick, channel->getName(), letter, arg, "Invalid limit"));
						continue ;
					}
					channel->setLimit(limit);
					constructMode(applied, lastSign, sign, letter);
					appliedArgs += " " + arg;
				}
				else
				{
					if (modes.limit != 0)
					{
						channel->setLimit(0);
						constructMode(applied, lastSign, sign, letter);
					}
				}
				break;
			case 'o':
				if (argIndex >= params.size())
				{
					_addToBroadcast(_user, err::needMoreParams(nick, "MODE"));
					continue ;
				}
				const std::string &targetNick = params[argIndex++];
				::User *target = channel->getMemberByNick(targetNick);
				if (!channel->isMember(target))
				{
					_addToBroadcast(_user, err::userNotInChannel(nick, targetNick, channel->getName()));
					continue ;
				}
				if (channel->isOperator(target) != adding)
				{
					if (adding)
						channel->addOperator(target);
					else
						channel->rmOperator(target);
					constructMode(applied, lastSign, sign, letter);
					appliedArgs += " " + target->getNickname();
				}
				break;
		}
	}
	if (!applied.empty())
	{
		_addToBroadcast(*channel,
			":" +
			helper::prefix(_user) +
			" MODE " +
			channel->getName() +
			" " +
			applied +
			appliedArgs +
			"\r\n");
	}
	return (this->_makeReturnInfo(0));
}
