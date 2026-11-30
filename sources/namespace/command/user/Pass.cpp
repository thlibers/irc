
#include "includes/namespace/commands.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/Logging.hpp"
#include "includes/User.hpp"
#include "includes/Message.hpp"
#include "includes/irc.hpp"

#include <cstddef>
#include <string>
#include <vector>
#include <bitset>

command::Pass::Pass(::User &user, const ::Message &message, std::string &server_password, s_handler_info &handler_info) :
		ACommand(user, message, handler_info),
		_server_password(server_password)
{ ; }

command::Pass::~Pass(void) { ; }

s_handler_info	command::Pass::run(void)
{
	std::vector<std::string>	params = this->_message.getParameter();

	// Do a snapshot of the registration flag
	_handler_info.user.snapshot_registration = _user.getFlags();

	// If a client is already registered
	if ((_user.getFlags() & ::User::REGISTER) == ::User::REGISTER)
	{
		_handler_info.exit_code = ERR_ALREADYREGISTRED;
		return (this->_handler_info);
	}

	// Check if the user have send empty parameter
	if (params.empty() || params[0].empty())
	{
		_handler_info.exit_code = ERR_NEEDMOREPARAMS;
		return (this->_handler_info);
	}

	// If the user have typed the wrong password. The extra parameters
	// of the PASS command are ignored: like every IRC command the first
	// parameter is the one who count (RFC 1459 section 4.1.1)
	if (params[0] != this->_server_password)
	{
		#ifdef DEBUG
		// Debug output
		Logging::info() << this->_user.getFd() << " have typed the wrong password : " << params[0];
		#endif
		_handler_info.exit_code = ERR_PASSWDMISMATCH;
		return (this->_handler_info);
	}

	// Debug output
	#ifdef DEBUG
	Logging::info() << this->_user.getFd() << " have connected using the password : " << params[0];
	#endif

	// Set the password flag to 1
	this->_user.setFlag(::User::PASSWD_SUPPLIED);
	#ifdef DEBUG
	Logging::info() << "Client " << this->_user.getFd() << " bits states " << std::bitset<3>(this->_user.getFlags()).to_string();
	#endif

	// If the user is not register
	if (_handler_info.user.snapshot_registration != ::User::REGISTER && _user.getFlags() == ::User::REGISTER)
	{
		#ifdef DEBUG
		Logging::info() << "Client " << this->_user.getFd() << " bits states " << std::bitset<3>(this->_user.getFlags()).to_string();
		#endif

		// Send him every welcome message
		_addToBroadcast(_user, replies::build(RPL_WELCOME, _handler_info));
		_addToBroadcast(_user, replies::build(RPL_YOURHOST, _handler_info));
		_addToBroadcast(_user, replies::build(RPL_CREATED, _handler_info));
		_addToBroadcast(_user, replies::build(RPL_MYINFO, _handler_info));
		_addToBroadcast(_user, replies::build(RPL_ISUPPORT, _handler_info));
		_addToBroadcast(_user, replies::build(ERR_NOMOTD, _handler_info));
	}
	return (this->_handler_info);
}
