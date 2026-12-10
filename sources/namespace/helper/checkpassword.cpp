
#include "includes/namespace/helper.hpp"
#include "includes/irc.hpp"

/*
 * @brief: Function that check if a provided password is valid.
 * @return:
 *     - The password as a std::string
 * @throw:
 *     - std::runtime_error with the reason of the throw
 */
std::string helper::checkPassword(char *_str)
{
	std::string password(_str);

	if (password.length() > 1024)
		throw std::runtime_error("The password is too long");
	helper::strtrim(password);
	return (password);
}
std::string helper::checkPassword(std::string &_str)
{
	if (_str.length() > 1024)
		throw std::runtime_error("The password is too long");
	helper::strtrim(_str);
	return (_str);
}
