#pragma once
#include "includes/Dispatcher.hpp"
// #include "includes/channel/Channel.hpp"
#include <cstddef>
#include <iostream>
#include <string>
#include <cstdlib>
#include <stdexcept>
#include <vector>
#include <map>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <cstring>
#include <inttypes.h> // uint16_t lib

class User;
class Channel;

// struct	s_global_channel
// {
// 	std::map<std::string, Channel *>	_channel;			// A vector who will store every channel currently available
//
// 	s_global_channel(void) : _channel() { ; };
// 	~s_global_channel(void)
// 	{
// 		for (map_it	it = _channel.begin() ; it != _channel.end() ; ++it)
// 		{
// 			std::vector<User *>	member_list;
//
// 			if ((*it).second)
// 				continue;
// 			const std::vector<User *> member_list = (*it).second->getMemberList();
// 			for (std::size_t i = 0 ; i < (*it).second->membersNb() ; i++)
// 			{
//
// 			}
// 		}
// 	}
//
// 	typedef std::map<std::string, Channel *>::iterator map_it ;
// }

class Server
{
	private:
		// --- SOCKET RELATED DATA ---
		const uint16_t 						_port;				//port sur lequel ecouter (uint16_t == short == 65535, le nombre de port possible)
		int									_listenfd;			//socket(du serveur) qui attend les ecoutes
		bool								_running;			//status, permet de sortir de la boucle au bon moment
		std::vector<struct pollfd>			_pollfds;			// fd que la fonction poll() surveille
		std::map<int, std::string>			_recvbuf;
		std::map<int, std::string>			_sendbuf;

		// --- IRC RELATED DATA ---
		std::map<int, User*>				_clients;			// retrouver un client via son fd (chaque client a un fd et un objet de la classe client)
		std::map<std::string, Channel *>	_channel;			// A vector who will store every channel currently available
		std::string							_create_at;			// Date et heure de lancement du serveur, envoyee dans 003 RPL_CREATED
		std::string							_psswd;				// mot de passe
		Dispatcher							*_dispatcher;		// A pointer to the dispatcher object

		// --- CLEANUP ---
		// Unlink a user from every channel before his deletion: the
		// channels forget him, he forgets them, and a channel left empty
		// is destroyed (the server owns the channel map)
		void _cleanupUserChannels(User *user);

		// --- BROADCAST ---
		// Tell every member of every channel of a departing user that he
		// left the server, before the cleanup unlinks him from them
		void _broadcastQuit(User *user);

	public:
		Server(const uint16_t port, const std::string &password);
		~Server();

		void Stop();
		void Run();
		void Accept();
		void SetupSocket();
		bool Receive(int fd);
		bool Send(size_t i);
		void QueueMessage(int fd, const std::string &msg);
		void Disconnect(size_t i);

		// --- GETTER ---
		// Used by the Dispatcher to reach the users, the channels and the
		// password of the server through the Server class
		std::map<int, User *>				&getClients(void);
		std::map<std::string, Channel *>	&getChannels(void);
		std::string							&getPassword(void);
		const std::string					&getCreateAt(void) const;
};
