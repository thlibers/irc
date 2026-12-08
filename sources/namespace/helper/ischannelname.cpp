
#include "includes/namespace/helper.hpp"

namespace helper
{
	bool isChannelName(const std::string &name)
	{
		return (!name.empty() && (name[0] == '#' || name[0] == '&'));
	}
}
