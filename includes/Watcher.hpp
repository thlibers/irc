
#include "includes/User.hpp"
#include "includes/channel/Channel.hpp"
#include <fstream>

class Watcher : public User
{
	private:
		std::string		_log_path;
		std::ofstream	_stream;

	public:
		Watcher(std::string &log_path);
		~Watcher(void);

		void	oldNickname(std::string &current_nick);
		void	joinChannel(Channel &channel);
};
