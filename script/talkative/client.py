## @file client.py
#  @brief Simulated IRC client used for load testing.
#
#  Each Client is a daemon thread that connects to an IRC server,
#  registers, joins a channel, answers PING keep-alives and sends
#  random chat messages at random intervals.

import random
import socket
import threading
import time


## A pool of words used to build random chat messages.
_WORDS = [
	"hello", "world", "bonjour", "salut", "coucou", "test", "42", "eza",
	"lol", "mdr", "ping", "pong", "irc", "server", "client", "channel",
	"chat", "message", "random", "hello world", "c'est parti", "ft_irc",
	"on est la", "quel beau serveur", "wesh", "bonne journee", "gg wp",
	"zZz..."
]


## @brief The class that represents one simulated IRC client.
#
#  Since each client is a thread, the class inherits from
#  threading.Thread.
class Client(threading.Thread):
	## @brief Construct a new client and prepare its (unconnected) socket.
	#
	#  The connection is only established when run() executes, i.e. after
	#  Thread.start() is called.
	#
	#  @param client_id   Numeric identifier; also used to build the nickname.
	#  @param host        IRC server hostname or IP address.
	#  @param port        IRC server TCP port.
	#  @param password    Connection password sent with PASS.
	#  @param channel     Channel every client joins after registration.
	#  @param events      queue.Queue shared with the TUI for event reporting.
	#  @param stop_event  threading.Event shared by every client; when set,
	#                     all clients shut down.
	def __init__(self, client_id, host, port, password, channel, events, stop_event):
		super().__init__(daemon=True, name=f"client-{client_id}")
		self._id = client_id
		self._nick = f"bot{client_id + 1}"
		self._host = host
		self._port = port
		self._password = password
		self._channel = channel
		self._events = events       # queue.Queue shared with the TUI
		self._stop = stop_event     # threading.Event shared by every client

		self._socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
		self._connected = False
		self._sent = 0
		self._recv = 0
		self._last = "registering..."
		self._next_chat = time.time() + random.uniform(0.5, 2.0)

	# -- reporting ---------------------------------------------------------

	## @brief Push one event to the TUI queue.
	#
	#  Never print() from the thread: the curses UI owns the screen.
	#
	#  @param direction  Direction marker, one of ">>", "<<", "--" or "!!".
	#  @param text       Text of the event to display.
	#  @return None
	def _emit(self, direction, text):
		self._events.put((self._id, self._nick, direction, text))

	## @brief Send one raw IRC line to the server and report it.
	#
	#  @param line  IRC protocol line (without trailing CRLF).
	#  @return None
	def _send(self, line):
		self._socket.sendall((line + "\r\n").encode("utf-8"))
		self._sent += 1
		self._emit(">>", line)

	# -- network -----------------------------------------------------------

	## @brief Read pending server data once and handle each received line.
	#
	#  Answers a server PING with a PONG to keep the connection alive.
	#
	#  @return None
	#  @exception ConnectionError Raised when the server closes the socket.
	def _recv_loop(self):
		try:
			data = self._socket.recv(4096)
		except socket.timeout:
			return
		except OSError:
			return
		if not data:
			raise ConnectionError("connection closed by server")

		for raw in data.decode("utf-8", errors="replace").split("\r\n"):
			if not raw:
				continue
			self._recv += 1
			self._emit("<<", raw)

			line = raw.split(" ")
			if len(line) >= 3 and line[1].upper() == "PRIVMSG":
				# Prefix ":nick!user@host" -> sender nick
				sender = line[0].lstrip(":").split("!")[0]
				target = line[2]
				# Private message (not a channel one): reply to the sender.
				# Self-check avoids an infinite bot-to-bot reply loop.
				if not target.startswith("#") and sender != self._nick:
					self._send(f"PRIVMSG {sender} :tqt j'existe encore")


	## @brief Send a random chat message when the (random) deadline is reached.
	#
	#  Each call reschedules the next message 0.5 to 3.0 seconds later.
	#
	#  @return None
	def _maybe_chat(self):
		if time.time() < self._next_chat:
			return
		msg = random.choice(_WORDS)
		self._send(f"PRIVMSG {self._channel} :{msg}")
		self._last = f"{self._channel} :{msg}"
		self._next_chat = time.time() + random.uniform(0.5, 3.0)

	# -- thread body -------------------------------------------------------

	## @brief Thread body: connect, register, join, then serve until stopped.
	#
	#  Connects to the server, performs the PASS/NICK/USER registration,
	#  joins the channel, then loops reading server data and sending random
	#  chat messages until the shared stop event is set. Always sends QUIT
	#  and closes the socket on exit.
	#
	#  @return None
	def run(self):
		try:
			# Connect without a timeout so a slow handshake is not cut
			self._socket.connect((self._host, self._port))
			self._socket.settimeout(0.2)   # non-blocking-ish reads
			self._connected = True
			self._emit("--", f"connected to {self._host}:{self._port}")

			self._send(f"PASS {self._password}")
			self._send(f"NICK {self._nick}")
			self._send(f"USER {self._nick} 0 * :ft_irc load test")
			time.sleep(0.3)                # let the registration settle
			self._send(f"JOIN {self._channel}")

			while not self._stop.is_set():
				self._recv_loop()
				self._maybe_chat()

		except Exception as exc:
			self._connected = False
			self._emit("!!", str(exc))

		finally:
			try:
				self._send("QUIT :bye")
			except Exception:
				pass
			self._connected = False
			try:
				self._socket.close()
			except Exception:
				pass
			self._emit("--", "disconnected")

	# -- state for the TUI -------------------------------------------------

	## @brief Return a small status snapshot for the TUI.
	#
	#  Integer reads are GIL-safe so this can be called from the UI thread.
	#
	#  @return Tuple (id, nick, connected, sent, recv, last).
	def status(self):
		return (self._id, self._nick, self._connected, self._sent, self._recv, self._last)
