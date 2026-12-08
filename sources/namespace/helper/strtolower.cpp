
#include "includes/namespace/helper.hpp"

std::string helper::strToLower(const std::string &str)
{
	std::string lower;

	for (size_t i = 0; i < str.size(); i++)
		lower += std::tolower(static_cast <unsigned char>(str[i]));
	return (lower);
}
