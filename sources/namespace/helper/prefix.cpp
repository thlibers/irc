
#include "includes/namespace/helper.hpp"
#include "includes/User.hpp"

std::string	helper::prefix(User &user)
{
	return (user.getNickname() + '!' + user.getUsername() + "@localhost");
}
