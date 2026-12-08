
#include "includes/namespace/helper.hpp"
#include <vector>

//	Garde les morceaux vides pour que les cles de "JOIN #a,#b ,cle" restent alignees sur les channels
std::vector <std::string> helper::split(const std::string &str, char sep)
{
	std::vector <std::string> parts;
	std::string part;
	std::istringstream stream(str);

	while (std::getline(stream, part, sep))
		parts.push_back(part);
	return (parts);
}
