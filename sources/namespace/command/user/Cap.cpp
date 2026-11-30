
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/Logging.hpp"
#include "includes/User.hpp"
#include "includes/Message.hpp"
#include "includes/irc.hpp"

#include <string>
#include <vector>

command::Cap::Cap(::User &user, const ::Message &message, s_handler_info &handler_info) :
		ACommand(user, message, handler_info)
{ ; }

command::Cap::~Cap(void) { ; }
/*
 * @name  run
 * @brief Handle the CAP negotiation between the client and the server
 * @note  The CAP answers are not numerics: like the PONG line they are
 *        built by hand ("CAP <nick|*> <subcommand> :<params>\r\n") and
 *        queued with _addToBroadcast, replies::build() cannot render them
 */
s_handler_info	command::Cap::run(void)
{
	// The first parameter is the requested subcommand
	const std::vector<std::string>	&params = _message.getParameter();

	// TODO: handle every subcommand:
	//  - "LS": answer with the capabilities supported by the server,
	//    an empty list is valid ("CAP * LS :\r\n")
	//  - "LIST": answer with the currently active capabilities
	//  - "REQ": answer "ACK" if every requested capability is supported,
	//    "NAK" otherwise
	//  - "END": the client gives up the negotiation, he continues with
	//    the classic PASS / NICK / USER registration: nothing to answer
	(void)params;

	// Stay silent until the subcommands are handled
	return (this->_handler_info);
}
