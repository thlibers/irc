#include "includes/Server.hpp"
#include "includes/Dispatcher.hpp"
#include "includes/Logging.hpp"
#include "includes/namespace/Replies.hpp"
#include "includes/namespace/helper.hpp"
#include "includes/User.hpp"
#include "includes/channel/Channel.hpp"
#include "includes/irc.hpp"
#include <cstddef>
#include <new>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <vector>

static volatile sig_atomic_t g_signal = 0;
/*
 * @brief: handler de SIGINT (Ctrl+C) et SIGQUIT (Ctrl+\). Leve g_signal pour
 *			que la boucle de Run() s arrete et que le serveur quitte proprement.
 */
static void handleSignal(int sig)
{
	(void)sig;
	g_signal = 1;
}
/*
 * @brief: construit la date et l heure actuelles sous la forme
 *         "Fri Nov 27 14:32:01 2026"
 * @note: std::ctime() laisse un '\n' en fin de string, strftime() n en met pas
 */
static std::string	currentTimestamp(void)
{
	char			buf[64];
	std::time_t		now = std::time(NULL);

	if (std::strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y", std::localtime(&now)) == 0)
		return ("");
	return (std::string(buf));
}
/*
 * @name  Server
 * @brief Constructor
 * @param port the port to listen
 * @param password the password to provided to enter on the connect on the server
 * @note  An memory allocation is done to create the dispatcher object
 */
Server::Server(const uint16_t port, const std::string &password): _port(port), _listenfd(-1), _running(false), _create_at(currentTimestamp()), _psswd(password)
{
	// Create the dispatcher object, the "std::nothrow" avoid new to throw a std::bad_alloc exception.
	// Ive do this to get a nice message output instead of a regular "Allocation failed: std::bad_alloc"
	this->_dispatcher = new(std::nothrow) Dispatcher(*this);
	if (!this->_dispatcher)
		throw (std::runtime_error("Failed to allocated memory for the command dispatcher"));
}
// le but ici est de liberer chaque client -> fermer son fd, et delete sa "fiche" client
// pour se balader dans la map client on a besoin d un iterateur, end pointe sur l element apres le dernier (comme '\0' sur une string)
// first = le fd du client
// second = l objet client (nom, mdp, etc)
// si jamais le socket serveur ecoute, faut le close aussi (_listenfd)

/*
 * @name  ~Server
 * @brief Destructor
 */
Server::~Server()
{
	if (this->_dispatcher)
		delete (this->_dispatcher);
	for (std::map<int, User*>::iterator it = _clients.begin();
		it != _clients.end();
		++it)
	{
		close(it->first);
		// Same cleanup as Disconnect: no channel must survive with a
		// pointer on a deleted member
		this->_cleanupUserChannels(it->second);
		delete it->second;
	}
	_clients.clear();
	// Safety net: a channel still in the map at this point (a guests-only
	// channel for example) is deleted, the map dies with the server
	for (std::map<std::string, Channel *>::iterator it = _channel.begin();
		it != _channel.end();
		++it)
	{
		delete (it->second);
	}
	_channel.clear();
	if(_listenfd != -1)
		close(_listenfd);
}
/*
 * @name   getClients
 * @brief  Get the map with every client
 * @return The std::map with every "User *" associated with the fd on it
 */
std::map<int, User *>	&Server::getClients(void)
{
	return (this->_clients);
}
/*
 * @name   getChannels
 * @brief  Get the vector with every channel on it
 * @return The std::vector with every "Channel *"
 */
std::map<std::string, Channel *>	&Server::getChannels(void)
{
	return (this->_channel);
}
/*
 * @name   getPassword
 * @brief  Get the string who contain the non hashed passwrrod
 * @return The std::string with the password written on it
 */
std::string				&Server::getPassword(void)
{
	return (this->_psswd);
}
/*
 * @name   getCreateAt
 * @brief  Get the date where the server have been created
 * @retrun the string with the time and date of when the server hhave been created
 */
const std::string		&Server::getCreateAt(void) const
{
	return (this->_create_at);
}
/*
 * @name   Stop
 * @brief  Stop the Server::run() function
 */
void Server::Stop()
{
	_running = false;
}
/*
* @brief:	boucle principale du serveur. Attend des evenements sur l ensemble
*			des fd surveilles (socket d ecoute + clients) et les traite, jusqu a
*			ce que _running passe a false.
* @throw:
*		- std::runtime_error si SetupSocket() echoue, ou si poll() echoue pour
*		  une autre raison qu une interruption par signal
* @note:
*		- c est le seul endroit qui appelle SetupSocket()
*/
void Server::Run()
{
	//premiere ligne handle le Ctrl + C
	// deuxieme ligne handle Ctrl + \ ;
	// troisieme ligne evite que le serv crash auto si on veut
	// ecrire sur une connexion fermee que le serv a pas encore traitee (ca ignore ce signal SIGPIPE)
	signal(SIGINT, handleSignal);
	signal(SIGQUIT, handleSignal);
	signal(SIGPIPE, SIG_IGN);

	SetupSocket();
	_running = true;
	Logging::info() << "The server has been launched on 0.0.0.0:" << _port << " at " << _create_at;
	while (_running && !g_signal)
	{
		// poll() ne lit ni n ecrit rien : ca endort le processus jusqu a ce qu au
		// moins un fd surveille soit pret, et ca renseigne les champs revents et
		// renvoie le nombre de fd concernes. ca evite d avoir 100% d utilisation cpu
		// car ca attend et ca interroge pas en boucle.
		// et ca evite aussi  de bloquer sur un seul client et donc de geler le serv
		int ready = poll(&_pollfds[0], _pollfds.size(), -1);

		if (ready == -1)
		{
			if (errno == EINTR)   // un signal a interrompu l attente, pas une erreur
				continue;         // on repart au while, qui retestera _running
			throw std::runtime_error("poll() failed");
		}

		// ici on sait que ready > 0 : au moins un fd a un evenement.
		for(size_t i = 0; i < _pollfds.size(); i++)
		{
			if(_pollfds[i].revents == 0)
				continue;
			if(_pollfds[i].fd == _listenfd)
			{
				if(_pollfds[i].revents & POLLIN)
				{
					Accept();
				}
			}
			else
			{
				// alive passe a false des qu une etape dit "ce client est a deconnecter" :
				// ca evite d appeler Send() sur un client mort et de deconnecter deux fois
				bool alive = true;


				// Le sens de Send() et Receive() ont ete swap car il provoquer un bug
				// lorsque l'on fessait ctrl+d dans nc qui ne vidait pas le buffer d'envoie.
				// Ducoup lorsque le client se fessait deco la prochaine personne qui prennais le fd
				// de l'ancien client avait tous l'output de l'ancienne personne. Si on aurait juste
				// a handle des clients comme irssi, hexcchat ou autre ça aurait ete ok mais
				// le sujet nous dit d'utiliser nc comme des golbar (si j'ai mal expliquer, regardais
				// dans le dossier qui s'appelle out, j'ai mis l'explication de glm quand il a trouver
				// le bug)
				if (_pollfds[i].revents & POLLOUT)
					alive = Send(i);
				// POLLIN = donnees a lire. POLLHUP / POLLERR = connexion coupee ou en erreur :
				// on appelle quand meme Receive(), recv() renverra 0 ou -1 et donc false
				if (alive && (_pollfds[i].revents & (POLLIN | POLLHUP | POLLERR)))
					alive = Receive(_pollfds[i].fd);
				// A command may have marked the user as dead (QUIT): the
				// _alive flag is the signal to drop the connection here,
				// once the command processing is over
				std::map<int, User *>::iterator	it_usr = _clients.find(_pollfds[i].fd);

				if (alive && it_usr != _clients.end() && !it_usr->second->isAlive())
					alive = false;
				if (!alive)
				{
					Disconnect(i);
					// la case i a ete supprimee, la suivante a pris sa place :
					// on recule pour ne pas la sauter au i++ de la boucle
					i--;
				}
			}
		}
	}
	for (std::map<int, User *>::const_iterator it = _clients.begin() ; it != _clients.end() ; ++it)
	{
		QueueMessage((*it).first, "ERROR :Server shutting down\r\n");
		// Send() prend un INDEX de _pollfds, pas un fd : on retrouve la case
		// du client avant d envoyer, sinon operator[] abort hors limites
		for (size_t i = 0; i < _pollfds.size(); i++)
		{
			if (_pollfds[i].fd == (*it).first)
			{
				Send(i);
				break ;
			}
		}
	}
	Logging::info() << "Server have been stopped";
}

/*
 * @brief: prepare le socket d ecoute du serveur. Apres l appel, le serveur est
 *         joignable sur _port : le noyau accepte les connexions entrantes et les
 *         empile dans une file, que Run() recuperera avec accept().
 * @throw:
 *     - std::runtime_error si un des appels echoue (socket, setsockopt, fcntl,
 *       bind, listen)
 * @note:
 *     - modifie _listenfd et ajoute la premiere entree de _pollfds
 *     - _listenfd ne transporte jamais de donnees : il ne sert qu a reserver le
 *       port et a produire de nouveaux fd via accept()
 *     - doit etre appelee une seule fois, au debut de Run()
 */
void Server::SetupSocket()
{
	// SOCK_STREAM = TCP : flux fiable et ordonne, indispensable pour IRC
	_listenfd = socket(AF_INET, SOCK_STREAM, 0);
	if (_listenfd == -1)
		throw std::runtime_error("socket() failed");

	// permet de relancer le serveur sans attendre la fin du TIME_WAIT de TCP,
	// sinon bind() echoue avec EADDRINUSE. A poser avant bind(), qui lit l option.
	int opt = 1;
	if (setsockopt(_listenfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
		throw std::runtime_error("setsockopt() failed");

	// serveur mono-thread : un seul appel bloquant gelerait tous les clients
	if (fcntl(_listenfd, F_SETFL, O_NONBLOCK) == -1)
		throw std::runtime_error("fcntl() failed");

	// memset a cause du champ de bourrage sin_zero, qui doit valoir 0.
	// htons / htonl : les en-tetes reseau sont en big endian, x86 en little endian.
	// INADDR_ANY (0.0.0.0) = ecouter sur toutes les interfaces de la machine.
	struct sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(_port);
	addr.sin_addr.s_addr = htonl(INADDR_ANY);

	// bind() reserve le port pour ce processus, mais les connexions sont encore
	// refusees. Cast impose par l API, generique (IPv4, IPv6, sockets unix).).
	if (bind(_listenfd, (struct sockaddr *)&addr, sizeof(addr)) == -1)
		throw std::runtime_error("bind() failed");

	// listen()  bascule le socket en mode passif :
	// le noyau prend en charge les poignees de main TCP seul et empile les connexions etablies.
	if (listen(_listenfd, SOMAXCONN) == -1)
		throw std::runtime_error("listen() failed");

	// events = ce qu on demande au noyau, revents = ce qu il y a trouve (il l ecrit).
	// POLLIN sur un socket d ecoute = "une connexion attend", pas "des donnees a lire".
	struct pollfd pfd;
	pfd.fd = _listenfd;
	pfd.events = POLLIN;
	pfd.revents = 0;
	_pollfds.push_back(pfd);
}

/*
 * @brief: recupere une connexion en attente sur _listenfd et commence a
 *         surveiller le nouveau client.
 * @note:
 *     - le fd client est passe en non-bloquant (ca ne s herite pas de _listenfd)
 *     - un echec n est pas fatal : on abandonne cette connexion, sans throw
 */
void Server::Accept()
{
	int fd = accept(_listenfd, NULL, NULL);
	if (fd == -1)
		return;
	if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
	{
		close(fd);
		return;
	}
	struct pollfd pfd;
	pfd.fd = fd;
	pfd.events = POLLIN;
	pfd.revents = 0;
	_pollfds.push_back(pfd);

	// Create the "User" object associated with the fd
	_clients[fd] = new(std::nothrow) User();
	if (!this->_clients[fd])
	{
		Logging::error() << "Failed to create the client for fd " << fd;

		// pas de send() ici : le sujet interdit tout send()/recv() hors de poll().
		// On abandonne simplement la connexion, le client verra le socket se fermer
		close(fd);
		_pollfds.pop_back();
		_clients.erase(fd);
	}
	else
	{
		this->_clients[fd]->setFd(fd);
		Logging::ok() << "New Client FD : " << fd;
	}
}

/*
 * @brief: lit ce que le client a envoye (un seul recv() par reveil de poll())
 *         et traite chaque ligne complete de son buffer de reception.
 * @param: fd, le socket du client
 * @return: false si le client est a deconnecter (connexion fermee ou erreur)
 * @note:
 *     - une ligne incomplete reste dans _recvbuf jusqu au prochain recv()
 *     - pour l instant chaque ligne est renvoyee au client (echo de test)
 */
bool Server::Receive(int fd)
{
	char		buf[512];
	ssize_t		n = recv(fd, buf, sizeof(buf), 0);
	if(n <= 0)
		return false;
	_recvbuf[fd].append(buf, n);
	size_t pos = _recvbuf[fd].find("\n");
	while (pos != std::string::npos)
	{
		// la ligne = tout ce qui precede le \n
		std::string line = _recvbuf[fd].substr(0, pos);

		// Parse and execute the command
		_dispatcher->executeCommand(fd, line);

		// on retire du buffer la ligne et son \n (d'ou le + 1)
		_recvbuf[fd].erase(0, pos + 1);

		// le buffer a change : on recherche la ligne suivante
		pos = _recvbuf[fd].find("\n");
	}
	return true;
}
/*
 * @name   _cleanupUserChannels
 * @brief  Unlink a user from every channel he has joined before his deletion
 * @param  user, the User about to be deleted, still alive
 * @note:
 *     - bidirectional: each channel forgets him (member, operator, guest)
 *       and he forgets each channel, nobody keeps a dangling pointer
 *     - rmMember() already removes the operator status, only the invite
 *       is left to clean with rmGuest()
 *     - a channel left empty has no reason to be: the _channel map owns
 *       it, so it is deleted and erased from the map
 *     - the joined list is copied first: removeChannel() modifies it
 *       while we walk through it
 *     - must be called BEFORE every "delete user" (Disconnect, ~Server)
 */
void Server::_cleanupUserChannels(User *user)
{
	if (!user)
		return ;

	const std::vector<Channel *>	joined = user->getChannelJoined();

	for (size_t i = 0; i < joined.size(); i++)
	{
		Channel	*channel = joined[i];

		if (!channel)
			continue ;

		// The channel forgets the user (member + operator, then the invite)...
		channel->rmMember(user);
		channel->rmGuest(user);
		// ...and the user forgets the channel
		user->removeChannel(channel);

		// An empty channel is destroyed: nobody must keep a pointer on
		// a deleted channel. The map key is the LOWERCASED name (see
		// Join), erasing by the raw name would miss the real entry when
		// the channel mixes cases ("#Alpha" vs key "#alpha") and would
		// leave a dangling pointer for the next JOIN
		if (channel->isChannelEmpty())
		{
			this->_channel.erase(helper::strToLower(channel->getName()));
			delete (channel);
		}
	}
}

/*
 * @name   _broadcastQuit
 * @brief  Tell every member of every channel of a departing user that he
 *         left the server, with the RFC line ":<prefix> QUIT :<reason>"
 * @param  user, the User about to be deleted, still linked to his channels
 * @note:
 *     - called by Disconnect() BEFORE _cleanupUserChannels(): once the
 *       user is unlinked the channels would not remember him anymore
 *     - covers both cases at once: a QUIT command (the reason was stored
 *       by the handler) and a dropped connection (the reason keeps its
 *       default "Client quit")
 *     - the departing user does not receive his own QUIT: his socket is
 *       closed right after, the line would never reach him
 *     - an unregistered user cannot be in a channel: the broadcast is
 *       skipped, his prefix would be empty anyway
 */
void Server::_broadcastQuit(User *user)
{
	if (!user || user->getNickname().empty())
		return ;

	const std::string	line = ":" + helper::prefix(*user) + " QUIT :"
								+ user->getQuitReason() + "\r\n";
	const std::vector<Channel *>	joined = user->getChannelJoined();

	for (size_t i = 0; i < joined.size(); i++)
	{
		const std::vector<User *>	&members = joined[i]->getMember();

		for (size_t j = 0; j < members.size(); j++)
		{
			if (members[j] && members[j] != user)
				this->QueueMessage(members[j]->getFd(), line);
		}
	}
}

/*
 * @brief: ferme la connexion d un client et oublie tout ce qui le concerne.
 * @param: i, l index du client dans _pollfds (pas son fd)
 * @note:
 *     - supprime la case i : l appelant doit reculer son index de boucle
 */
void Server::Disconnect(size_t i)
{
	int fd = _pollfds[i].fd;
	close(fd);
	// find() et pas _clients[fd] : operator[] recreerait une entree si elle n existe pas.
	// On delete l objet AVANT d effacer l entree, sinon on perd le pointeur (fuite)
	std::map<int, User*>::iterator it = _clients.find(fd);
	if (it != _clients.end())
	{
		// Mark the user as dead before anything else: everything who hold
		// a pointer on him can check isAlive() between the mark and the
		// cleanup instead of using a stale User
		it->second->setAlive(false);

		// Tell the members of his channels that he left the server,
		// before the unlink: the cleanup below empties his channel list
		this->_broadcastQuit(it->second);

		// The user is unlinked from every channel before the delete: the
		// channels would keep a dangling pointer on him otherwise
		this->_cleanupUserChannels(it->second);

		delete it->second;
		_clients.erase(it);
	}
	_pollfds.erase(_pollfds.begin() + i);
	_recvbuf.erase(fd);
	_sendbuf.erase(fd);
	Logging::ok() << "Client : " << fd << " disconnected";
}

/*
 * @brief: met un message en attente d envoi pour un client. Rien n est envoye
 *         ici : on active POLLOUT et c est Send() qui fera le send().
 * @param: fd, le socket du destinataire
 * @param: msg, le texte a envoyer, "\r\n" compris
 */
void Server::QueueMessage(int fd, const std::string &msg)
{
	/* Placeholder that return the message sent by the user */
	_sendbuf[fd] += msg;
	for(size_t i = 0; i < _pollfds.size(); i++)
	{
		if(_pollfds[i].fd == fd)
		{
			_pollfds[i].events |= POLLOUT;
		}
	}
}
/*
 * @brief: envoie au client ce que son buffer d envoi contient. Si tout n est
 *         pas parti, le reste attend le prochain POLLOUT.
 * @param: i, l index du client dans _pollfds
 * @return: false si le client est a deconnecter
 * @note:
 *     - POLLOUT est desactive une fois le buffer vide, sinon poll() se
 *       reveillerait en boucle
 */
bool Server::Send(size_t i)
{
	ssize_t n = 0;
	int fd = _pollfds[i].fd;

	if (_sendbuf[fd].size() != 0)
	{
		n = send(fd, _sendbuf[fd].c_str(), _sendbuf[fd].size(), MSG_NOSIGNAL);
		if(n <= 0)
			return false;
	}
	_sendbuf[fd].erase(0, n);
	if(_sendbuf[fd].empty())
		_pollfds[i].events &= ~POLLOUT;
	return true;
}
