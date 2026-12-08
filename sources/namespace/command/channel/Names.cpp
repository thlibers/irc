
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

command::Names::Names(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map) :
		ACommand(user, message, handler_info),
		_channel_map(channel_map)
{ ; }

command::Names::~Names(void) { ; }
void	command::Names::_read_user_on_channel(Channel *channel)
{
	// Prepare the moving iterator for the vector who contain every user on the channel
	const std::vector<std::string>	user_list = channel->getMemberList();

	// Iterate through every user on the channel
	for (std::vector<std::string>::const_iterator ite = user_list.begin(); ite < user_list.end(); ++ite)
	{
		// Prepare the message and append the name of everyone on the channel at the end of the line
		_addToBroadcast(_user, rpl::namReply(_user.getNickname(), channel->getName(), *ite));
	}
}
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

	// If the user doesnt give parameter, it should display every channel available
	if (params.empty())
	{
		// Prepare the moving iterator for map who contain every channel
		std::map<std::string, Channel *>::const_iterator	it = _channel_map.begin();

		// Iterate through every elements of our map
		for ( ; it != _channel_map.end() ; ++it)
			_read_user_on_channel((*it).second);
	}
	// If the user have give parameter, we will iterate through every parameter
	// and list every channel that we want see the user list
	else
	{
		// Initialize our iterator who will iterate through every parameter
		std::vector<std::string>::const_iterator	it = params.begin();

		// Loop through every parameter
		for ( ; it != params.end() ; ++it)
		{
			// find() et pas operator[] : operator[] creerait une entree NULL
			// dans la map pour un channel inexistant, qu un NAMES sans
			// parametre dereferencerait ensuite (segfault)
			std::map<std::string, Channel *>::const_iterator	channel_it = _channel_map.find(helper::strToLower(*it));

			// If the channel doesnt exist
			if (channel_it == _channel_map.end())
			{
				// Say to the user that the channel doesnt exist
				_addToBroadcast(_user, err::noSuchChannel(_user.getNickname(), *it));
				continue;
			}
			_read_user_on_channel(channel_it->second);
		}
	}
	// Say that we have sent everything
	_addToBroadcast(_user, rpl::endOfNames(_user.getNickname(), ""));

	return (this->_makeReturnInfo(0));
}
