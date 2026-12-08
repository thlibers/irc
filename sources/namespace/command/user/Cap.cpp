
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
 * @note  This server supports no capability: the LS / LIST lists stay
 *        empty and every REQ is refused with a NAK. It is enough for
 *        hexchat / irssi / weechat: they fall back on the classic
 *        PASS / NICK / USER registration after the negotiation
 * @note  The CAP answers are not numerics: like the PONG line they are
 *        built by err::capLine() and queued with _addToBroadcast,
 *        replies::build() cannot render them
 */
s_handler_info	command::Cap::run(void)
{
	// The first parameter is the requested subcommand
	const std::vector<std::string>	&params = _message.getParameter();

	// "CAP" without any subcommand is malformed
	if (params.empty() || params[0].empty())
		return (this->_makeReturnInfo(ERR_INVALIDCAPCMD, ""));

	const std::string	&subcommand = params[0];

	#ifdef DEBUG
	Logging::info() << "Client " << _user.getFd() << " CAP " << subcommand;
	#endif

	if (subcommand == "LS")
	{
		// Answer with the capabilities supported by the server: none.
		// The optional version parameter (ex. "CAP LS 302") is ignored
		_addToBroadcast(_user, err::capLine(_user.getNickname(), "LS", ""));
	}
	else if (subcommand == "LIST")
	{
		// Answer with the currently active capabilities: none
		_addToBroadcast(_user, err::capLine(_user.getNickname(), "LIST", ""));
	}
	else if (subcommand == "REQ")
	{
		// The requested capabilities: after ':' ("CAP REQ :multi-prefix")
		// or as a plain second parameter ("CAP REQ multi-prefix")
		std::string	requested = _message.getTextMessage();

		if (requested.empty() && params.size() > 1)
			requested = params[1];

		// No capability is supported: the whole request is refused.
		// A NAK on everything is how a server says "continue without
		// any capability", the client then sends CAP END and goes on
		// with the registration
		_addToBroadcast(_user, err::capLine(_user.getNickname(), "NAK", requested));
	}
	else if (subcommand == "END")
	{
		// The client ends the negotiation: nothing to answer, it
		// continues with the classic PASS / NICK / USER registration
		;
	}
	else
		return (this->_makeReturnInfo(ERR_INVALIDCAPCMD, subcommand));
	return (this->_makeReturnInfo(0));
}
