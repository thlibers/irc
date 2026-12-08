
#pragma once

#include <cstddef>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <inttypes.h>
#include <string>
#include <map>
#include <vector>

#include "includes/namespace/Replies.hpp"

class User;
class Message;

struct s_user
{
	// --- ATTRIBUTE ---
	std::string	nick;					//	The nickname of the user how will recieve the message
	std::string	username;				//	The username of the usr who will recieve the message
	std::string	host;					//	The hostname is just the server name
	std::string	date;					//	When the server was started, needed by 003
	std::string	command;				//	The command who have trigger the reply
	std::string	target;					//	The faulty nick / channel, needed by 401 / 432 / 433 / ...
	uint8_t		snapshot_registration;	// Snapshot of the 8 bits
	int			fd;

	// --- CONSTRUCTOR ---

	s_user(void) :
		nick(),
		username(),
		host(SERVER_NAME),
		date(),
		command(),
		target(),
		snapshot_registration(0),
		fd(0)
	{ ; };
	s_user(const ::Message &msg) :
		nick(),
		username(),
		host(SERVER_NAME),
		date(),
		command(msg.getCommand()),
		target(),
		snapshot_registration(0),
		fd(-1)
	{ ; };
	s_user(const ::User &user, const ::Message &msg) :
		nick(rpl::client(user.getNickname())),
		username(user.getUsername()),
		host(SERVER_NAME),
		date(),
		command(msg.getCommand()),
		target(),
		snapshot_registration(user.getFlags()),
		fd(user.getFd())
	{ ; }
	s_user(const ::User &user, const ::Message &msg, const std::string &date) :
		nick(rpl::client(user.getNickname())),
		username(user.getUsername()),
		host(SERVER_NAME),
		date(date),
		command(msg.getCommand()),
		target(),
		snapshot_registration(user.getFlags()),
		fd(user.getFd())
	{ ; }
	~s_user(void) { ; }

	void clear(void)
	{
		nick.clear(), username.clear(), host = SERVER_NAME, date.clear(),
		command.clear(), target.clear(), snapshot_registration = 0, fd = -1;
	}
};
/*
 * @typdef t_users
 * @brief  Typedef to a vector of struct s_user
 */
typedef std::vector<s_user> t_users ;
/*
 * @struct s_broadcast
 * @brief  A struct who contain broadcasting information
 */
struct s_broadcast
{
	User				*target_ptr;		/* A pointer to the user who will recieve the message */
	std::string			message_to_send;	/* The message itself, contain CRLN (\r\n) */

	s_broadcast(User &target, const std::string &message):
		target_ptr(&target),
		message_to_send(message)
	{;}
	~s_broadcast(void) { ; };
};
typedef std::vector<struct s_broadcast> t_broadcasts ;

typedef struct s_handler_info
{
	t_broadcasts	broadcasts;				/* A vector of "broadcast" who will contain every
											information to send a message to other person */
	struct s_user	user;					/* A simple struct user who contain user information on it */
	uint16_t		exit_code;				/* The IRC code that the commande have returned */

	s_handler_info(void):
		broadcasts(),
		user(),
		exit_code(0)
	{;}
	s_handler_info(const ::Message &msg) :
		broadcasts(),
		user(msg),
		exit_code(0)
	{ ; }
	s_handler_info(const ::User &user, const ::Message &msg) :
		broadcasts(),
		user(user, msg),
		exit_code(0)
	{ ; }
	s_handler_info(const ::User &user, const ::Message &msg, int code) :
		user(user, msg),
		exit_code(code)
	{ ; }
	s_handler_info(const ::User &user, const ::Message &msg, const std::string &date) :
		broadcasts(),
		user(user, msg, date),
		exit_code(0)
	{ ; }

	void clear(void)
	{
		broadcasts.clear();
		user.clear();
		exit_code = 0;
	}
}	t_handler_info;

/*
 * @brief: Convert an IRC code + a handler context into the real reply line
 * @note:  Defined here instead of Replies.hpp because it needs the full
 *         definition of s_handler_info: the replies namespace is reopened
 *         so every existing call stays "replies::build(code, rtn_i)"
 */
namespace replies
{
	inline std::string	build(uint16_t code, const s_handler_info &rtn_i)
	{
		switch (code)
		{
			//	Registration burst, sent once the three flags are up
			case RPL_WELCOME:			return (rpl::welcome(rtn_i.user.nick, rtn_i.user.username, rtn_i.user.host));
			case RPL_YOURHOST:			return (rpl::yourHost(rtn_i.user.nick));
			case RPL_CREATED:			return (rpl::created(rtn_i.user.nick, rtn_i.user.date));
			case RPL_MYINFO:			return (rpl::myInfo(rtn_i.user.nick));
			case RPL_ISUPPORT:			return (rpl::iSupport(rtn_i.user.nick));
			case ERR_NOMOTD:			return (err::noMotd(rtn_i.user.nick));

			//	Connection / registration errors
			case ERR_NEEDMOREPARAMS:	return (err::needMoreParams(rtn_i.user.nick, rtn_i.user.command));
			case ERR_ALREADYREGISTRED:	return (err::alreadyRegistered(rtn_i.user.nick));
			case ERR_PASSWDMISMATCH:	return (err::passwdMismatch(rtn_i.user.nick));
			case ERR_NOTREGISTERED:		return (err::notRegistered(rtn_i.user.nick));
			case ERR_NONICKNAMEGIVEN:	return (err::noNicknameGiven(rtn_i.user.nick));
			case ERR_ERRONEUSNICKNAME:	return (err::erroneusNickname(rtn_i.user.nick, rtn_i.user.target));
			case ERR_NICKNAMEINUSE:		return (err::nicknameInUse(rtn_i.user.nick, rtn_i.user.target));
			case ERR_INVALIDUSERNAME:	return (err::invalidUsername(rtn_i.user.nick));

			//	PRIVMSG / command errors
			case ERR_NORECIPIENT:		return (err::noRecipient(rtn_i.user.nick, rtn_i.user.command));
			case ERR_NOTEXTTOSEND:		return (err::noTextToSend(rtn_i.user.nick));
			case ERR_NOSUCHNICK:		return (err::noSuchNick(rtn_i.user.nick, rtn_i.user.target));
			case ERR_CANNOTSENDTOCHAN:	return (err::cannotSendToChan(rtn_i.user.nick, rtn_i.user.target));
			case ERR_BADCHANMASK:		return (err::badChanMask(rtn_i.user.nick, rtn_i.user.target));
			case ERR_UNKNOWNCOMMAND:	return (err::unknownCommand(rtn_i.user.nick, rtn_i.user.command));

			//	PING errors
			case ERR_NOORIGIN:			return (err::noOrigin(rtn_i.user.nick));
			case ERR_NOSUCHSERVER:		return (err::noSuchServer(rtn_i.user.nick, rtn_i.user.target));

			//	CAP errors
			case ERR_INVALIDCAPCMD:		return (err::invalidCapCmd(rtn_i.user.nick, rtn_i.user.target));

			default:					return ("");
		}
	}
}


/*
 * @namespace command
 * @brief     Every IRC command class (ACommand, Nick, Pass, Privmsg, User)
 *            live in the "command" namespace. See includes/command/.
 */
namespace command
{
	/*
	 * @brief: This class is the base class of every commande
	 * @detail: Pure virtual abstract class who will store the user who have sent the
	 *          message and the message itself.
	 */
	class ACommand
	{
		protected:
			::User			&_user;
			const ::Message	&_message;
			// The shared context owned by the dispatcher: every command
			// writes its reply into it instead of building its own
			s_handler_info	&_handler_info;

			/*
			 * @brief: Fill the shared handler context (owned by the dispatcher,
			 *         every command holds a reference to it) with the fresh
			 *         identity of the sender at the exact moment of the return:
			 *         the errors happen before any change, the success is
			 *         reported after them
			 * @param: code, the IRC code to answer, 0 = nothing to send
			 * @param: target, the faulty nick / channel when there is one
			 * @return: the shared context, ready to be given to replies::build
			 */
			s_handler_info	_makeReturnInfo(uint16_t code, const std::string &target = "") const;

			/*
			 * @brief: Queue a message for a single user in the shared handler
			 *         context, the dispatcher sends it once the command
			 *         has returned
			 * @param: target, the User who will recieve the message
			 * @param: message, the message itself, contain CRLN (\r\n)
			 */
			void	_addToBroadcast(::User &target, const std::string &message);
			/*
			 * @brief: Queue the same message for every member of a channel
			 * @param: target, the Channel whose members will recieve the message
			 * @param: message, the message itself, contain CRLN (\r\n)
			 * @param: exclude, a member who will not recieve the message (the
			 *         sender for example), NULL = nobody excluded
			 */
			void	_addToBroadcast(::Channel &target, const std::string &message, const ::User *exclude = NULL);

		public:
			ACommand(::User &user, const ::Message &message, s_handler_info &handler_info);

			virtual ~ACommand(void) = 0;
			virtual s_handler_info run(void) = 0;

			class FailedExec : public std::exception
		{
			private:
				uint16_t	_code;
				std::string	_msg;

			public:
				FailedExec(void) :
					_code(0),
					_msg("")
					{;}
				FailedExec(std::string msg) :
					_code(0),
					_msg(msg)
				{;}
				FailedExec(uint16_t code, std::string msg) :
					_code(code),
					_msg(msg)
				{;}
				FailedExec(uint16_t code, std::string msg, std::string format) :
					_code(code),
					_msg(msg)
				{
					(void)_code;
					std::size_t	form = msg.find("%s");
					if (form != std::string::npos)
						this->_msg.replace(form, 2, format);
				}
				~FailedExec(void) throw() {;}

				virtual const char *what(void) const throw()
				{
					return (_msg.c_str());
				}
		};
	};
	/*
	 * @brief  This class is the representation of the NICK command
	 * @detail It inherit from ACommand pure abstract class
	 * @usage  NICK <nickname>
	 */
	class Nick : public ACommand
	{
		private:
			const std::map<int, ::User *>	&_user_map;
		public:
			Nick(::User &user, const ::Message &message, const std::map<int, ::User *> &user_map, s_handler_info &handler_info);
			Nick(Nick &cpy);
			~Nick(void);

			s_handler_info	run(void);
	};
	/*
	 * @brief:  This class is the representation of the PASS command
	 * @detail: It inherit from ACommand pure abstract class
	 * @usage  PASS <server password>
	 */
	class Pass : public ACommand
	{
		private:
			std::string &_server_password;
		public:
			Pass(::User &user, const ::Message &message, std::string &server_password, s_handler_info &handler_info);
			~Pass(void);

			s_handler_info	run(void);
	};
	/*
	 * @brief:  This class is the representation of the USER command
	 * @detail: It inherit from ACommand pure abstract class
	 * @usage  USER <username> <> <> :<realname>
	 */
	class User : public ACommand
	{
		public:
			User(::User &user, const ::Message &message, s_handler_info &handler_info);
			~User(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Cap
	 * @brief Capability negotiation with the client (used by hexchat, irssi, ...)
	 * @usage CAP <LS|LIST|REQ|END> [<parameters>]
	 */
	class Cap : public ACommand
	{
		public:
			Cap(::User &user, const ::Message &message, s_handler_info &handler_info);
			~Cap(void);

			s_handler_info	run(void);
	};
	/*
	 * @brief:  This class is the representation of the PRIVMSG command
	 * @detail: It inherit from ACommand pure abstract class
	 * @usage  PRIVMSG <user/channel>,... : <message>
	 */
	class Privmsg : public ACommand
	{
		private:
			// The map with every connected user, used to check that the
			// target of the message exists (ERR_NOSUCHNICK)
			std::map<int, ::User *>		&_user_map;
			// A reference to the map who contain every channel, used to
			// check that the target channel exists (ERR_CANNOTSENDTOCHAN)
			std::map<std::string, Channel *>	&_channel_map;
		public:
			Privmsg(::User &user, const ::Message &message, std::map<int, ::User *> &user_map, std::map<std::string, Channel *> &channel_map, s_handler_info &handler_info);
			Privmsg(Privmsg &cpy);
			~Privmsg(void);

			s_handler_info	run(void);

		// class FailedExec : public std::runtime_error
		// {
		// 	private:
		// 		std::string _message;
		// 	public:
		// 		FailedExec(void);
		// 		FailedExec(std::string messasge);
		// 		virtual ~FailedExec(void);
		// 		virtual const char	*what(void) const throw();
		// };
	};
	/*
	 * @name  Ping
	 * @brief Know from the client view if the server is still up
	 * @usage PING <server1> [<server2>]
	 */
	class Ping : public ACommand
	{
		public:
			Ping(::User &user, const ::Message &message, s_handler_info &handler_info);
			~Ping(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Quit
	 * @brief Disconnect the client
	 * @usage QUIT
	 */
	class Quit : public ACommand
	{
		public:
			Quit(::User &user, const ::Message &message, s_handler_info &handler_info);
			~Quit(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Join
	 * @brief Join a channel
	 * @usage JOIN <channel>
	 */
	class Join : public ACommand
	{
		private:
			std::map<std::string, Channel *> &_channel_map;	// A reference to the map who contain every channel

			void	_joinAChannel(const std::string &channel_name, const std::string &channel_password);
			void	_displayAChannel(Channel *&channel);
		public:
			Join(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_vec);
			~Join(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Part
	 * @brief Leave one or more channel(s)
	 * @usage PART <channel>[,<channel>...] [<reason>]
	 */
	class Part : public ACommand
	{
		private:
			std::map<std::string, Channel *>	&_channel_map;	// A reference to the map who contain every channel
			void								_leaveAChannel(const std::string &channel_name, const std::string &reason_of_leaving);
		public:
			Part(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map);
			~Part(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Names
	 * @brief List every user of one or more channel(s)
	 * @usage NAMES [<channel>[,<channel>...]]
	 */
	class Names : public ACommand
	{
		private:
			std::map<std::string, Channel *>	&_channel_map;	// A reference to the map who contain every channel

			void								_read_user_on_channel(Channel *channel);

		public:
			Names(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map);
			~Names(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Mode
	 * @brief Query or change the mode(s) of a channel or a user
	 * @usage MODE <channel|nick> [[+|-]<modechar> [<parameter>]]
	 */
	class Mode : public ACommand
	{
		private:
			std::map<std::string, Channel *>	&_channel_map;	// A reference to the map who contain every channel

			bool	isChannelName(const std::string &name);
			bool	isValidChannelName(const std::string &name);
		public:
			Mode(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map);
			~Mode(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Topic
	 * @brief Get or change the topic of a channel
	 * @usage TOPIC <channel> [<topic>]
	 */
	class Topic : public ACommand
	{
		private:
			std::map<std::string, Channel *>	&_channel_map;	// A reference to the map who contain every channel

		public:
			Topic(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map);
			~Topic(void);

			s_handler_info	run(void);
	};
	/*
	 * @name  Kick
	 * @brief Remove a user from a channel (operators only)
	 * @usage KICK <channel> <user> [<comment>]
	 */
	class Kick : public ACommand
	{
		private:
			std::map<std::string, Channel *>	&_channel_map;	// A reference to the map who contain every channel

		public:
			Kick(::User &user, const ::Message &message, s_handler_info &handler_info, std::map<std::string, Channel *> &channel_map);
			~Kick(void);

			s_handler_info	run(void);
	};

	//TEMPLATE CTRL+C ; CTRL+V
// 	class UNSET : public ACommand
// 	{
// 		public:
// 			UNSET(::User &user, const ::Message &message);
// 			~UNSET(void);
//
// 			s_handler_info	run(void);
// 	};
}
