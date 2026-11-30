
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/commands.hpp"

command::Quit::Quit(::User &user, const ::Message &message, s_handler_info &handler_info) :
	ACommand(user, message, handler_info)
{ ; }

command::Quit::~Quit(void)
{ ; }

s_handler_info	command::Quit::run(void)
{
	this->_user.setAlive(false);
	return (this->_makeReturnInfo(0));
}
