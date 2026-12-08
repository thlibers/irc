
#pragma once

#include <string>
#include <sstream>
#include <string>
#include <vector>
#include <inttypes.h>

class User;

namespace helper
{
	/*
	 * @brief: Convert a C++ string to any value
	 * @return:
	 *     - The value of the string in a the desired type
	 */
	template <typename T>
	T		strtoany(const std::string str) throw()
	{
		std::stringstream ss(str);
		T converted;
		ss >> converted;
		return converted;
	}

	bool						strisdigit(const std::string &str) throw();

	uint16_t					checkPort(const char *cstr_port);
	uint16_t					checkPort(const std::string &str);

	std::string					checkPassword(char *_str);
	std::string					checkPassword(std::string &_str);

	std::string					strtrim(std::string &str) throw();

	std::string					strupper(const std::string &str);
	std::string					strToLower(const std::string &str);

	std::vector <std::string>	split(const std::string &str, char sep);

	bool						isChannelName(const std::string &name);
	bool						isValidChannelName(const std::string &name);
	bool						isValidNickname(const std::string &nick);
	std::string					prefix(User &user);
}
