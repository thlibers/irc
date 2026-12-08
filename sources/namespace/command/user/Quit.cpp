
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/commands.hpp"

#include <string>
#include <vector>

command::Quit::Quit(::User &user, const ::Message &message, s_handler_info &handler_info) :
	ACommand(user, message, handler_info)
{ ; }

command::Quit::~Quit(void)
{ ; }

s_handler_info	command::Quit::run(void)
{
	const std::vector<std::string>	&params = _message.getParameter();

	// The reason is everything after ':' ("QUIT :gone fishing"), fallback
	// on the plain parameter ("QUIT gone") when there is no ':'
	std::string	reason = _message.getTextMessage();

	if (reason.empty() && !params.empty() && !params[0].empty())
		reason = params[0];

	// Keep the default "Client quit" when no reason was provided: the
	// server broadcasts it to the channels of the user when his
	// connection is dropped
	if (!reason.empty())
		this->_user.setQuitReason(reason);

	this->_user.setAlive(false);
	return (this->_makeReturnInfo(0));
}
