
#include "includes/namespace/helper.hpp"

#include <cctype>

/*
 * @brief: Check the validity of a nickname following the RFC 1459 grammar
 *         <nick> ::= <letter> { <letter> | <number> | <special> }
 * @note:
 *     - The first character must be a letter, never a digit or a special
 *     - The maximum length is nine characters (section 1.2 of the RFC)
 *     - The calls to <cctype> are made on an unsigned char: passing a
 *       negative char (possible because IRC is an 8-bit protocol) would
 *       be an undefined behaviour
 * @param: nick, the nickname to check
 * @return: true if the nickname is valid, false if it is not
 */
namespace helper
{
	bool isValidNickname(const std::string &nick)
	{
		const std::string	specials("-[]\\`^{}");

		if (nick.empty() || nick.size() > 9)
			return (false);
		if (!std::isalpha(static_cast<unsigned char>(nick[0])))
			return (false);
		for (size_t i = 1; i < nick.size(); i++)
		{
			unsigned char	c = static_cast<unsigned char>(nick[i]);

			if (!std::isalnum(c) && specials.find(nick[i]) == std::string::npos)
				return (false);
		}
		return (true);
	}
}
