
#include "includes/namespace/helper.hpp"

/*
 * @brief: This function if a string is valid channel name
 * @return: True if the character is part of the set or False if is not
 */
namespace helper
{
	bool isValidChannelName(const std::string &name)
	{
		if (!isChannelName(name) || name.size() < 2 || name.size() > 50)
			return (false);
		for (size_t i = 1; i < name.size(); ++i)
		{
			unsigned char c = name[i];
			if (c == ' ' || c == ',' || c == ':' || c < 32 || c == 127)
				return (false);
		}
		return (true);
	}
}
