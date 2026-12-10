
#pragma once

#include <string>
#include <inttypes.h>

/* --- IRC PROPERTIES --- */

// The name of the server (no shit)
#define SERVER_NAME		"ircserv"
// The version of this server
#define SERVER_VERSION	"ircserv-1.0"
// The maximum of character that a topic can have
#define TOPICLEN 256
// The maximum of character that a username can have
#define USERLEN			12
// The maximum of character that a real name can have
#define REALLEN			128
// The user modes supported by this server
#define USER_MODES		"o"
// The channel modes supported by this server
#define CHANNEL_MODES	"iklot"
/*
 * ===================
 * = IRC REPLY CODES =
 * ===================
 *
 * Only the codes actually sent by the server are kept here.
 * Each one is referenced by a rpl::/err:: function in includes/namespace/Replies.hpp.
 * Full reference : https://modern.ircdocs.horse/#numerics
 */

/*
 * Replies sent once PASS + NICK + USER are valid (001 is what
 * tells the client that it is now fully connected)
 */
#define RPL_WELCOME                  001
#define RPL_YOURHOST                 002
#define RPL_CREATED                  003
#define RPL_MYINFO                   004
#define RPL_ISUPPORT                 005

/*
 * Replies used by the commands (MODE, TOPIC, JOIN, NAMES, INVITE, ...)
 */
#define RPL_UMODEIS                  221
#define RPL_CHANNELMODEIS            324
#define RPL_NOTOPIC                  331
#define RPL_TOPIC                    332
#define RPL_INVITING                 341
#define RPL_NAMREPLY                 353
#define RPL_ENDOFNAMES               366
#define RPL_ENDOFBANLIST             368

/*
 * Error replies, one per failure case handled by the server
 */
#define ERR_NOSUCHNICK               401
#define ERR_NOSUCHSERVER             402
#define ERR_NOSUCHCHANNEL            403
#define ERR_CANNOTSENDTOCHAN         404
#define ERR_NOORIGIN                 409
#define ERR_INVALIDCAPCMD            410
#define ERR_NORECIPIENT              411
#define ERR_NOTEXTTOSEND             412
#define ERR_UNKNOWNCOMMAND           421
#define ERR_NOMOTD                   422
#define ERR_NONICKNAMEGIVEN          431
#define ERR_ERRONEUSNICKNAME         432
#define ERR_NICKNAMEINUSE            433
#define ERR_USERNOTINCHANNEL         441
#define ERR_NOTONCHANNEL             442
#define ERR_USERONCHANNEL            443
#define ERR_NOTREGISTERED            451
#define ERR_NEEDMOREPARAMS           461
#define ERR_ALREADYREGISTRED         462
#define ERR_PASSWDMISMATCH           464
#define ERR_INVALIDUSERNAME          468
#define ERR_CHANNELISFULL            471
#define ERR_UNKNOWNMODE              472
#define ERR_INVITEONLYCHAN           473
#define ERR_BADCHANNELKEY            475
#define ERR_BADCHANMASK              476
#define ERR_CHANOPRIVSNEEDED         482
#define ERR_UMODEUNKNOWNFLAG         501
#define ERR_USERSDONTMATCH           502
#define ERR_INVALIDMODEPARAM         696
