
<div align="center">
	<h1>SERVER</h1>
</div>

This documentation explains the heart of `ircserv`: the **Server** class — how it opens its listening socket, how its single `poll()<sup>1</sup>` loop watches every connection, reads and writes through buffers, and cleans everything on disconnection and shutdown.

The server is **mono-threaded C++98**. One loop watches every fd<sup>2</sup>, and each client is an fd plus a `User` object. The `Server` owns everything (clients, channels, buffers), while the **Dispatcher** does the command logic — how a line is parsed and executed is covered in [COMMAND.md](COMMAND.md), and the protocol itself in [IRC.md](IRC.md).

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [OVERVIEW](#overview)
- [THE SERVER CLASS](#the-server-class)
- [SOCKET SETUP](#socket-setup)
- [THE EVENT LOOP](#the-event-loop)
	- [THE EVENT LOOP WAKE-UP](#the-event-loop-wake-up)
	- [THE EVENT LOOP ROUTING](#the-event-loop-routing)
- [CLIENTS](#clients)
	- [CLIENTS ACCEPT](#clients-accept)
	- [CLIENTS RECEIVE](#clients-receive)
	- [CLIENTS SEND](#clients-send)
	- [CLIENTS DISCONNECTION](#clients-disconnection)
- [SHUTDOWN](#shutdown)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>OVERVIEW</h1>
</div>

The whole life of the server fits in one sentence: **sleep until a fd is ready, serve it, repeat**. `Run()` never reads or writes on its own — every `recv()` and `send()` happens from a `poll()` wake-up, as the ft_irc subject requires.

Three families of data make it work:

- **the watched fds** — `_pollfds`, one entry per socket (the listening one first, then one per client);
- **the buffers** — `_recvbuf` and `_sendbuf`, two `std::map<int, std::string>` keyed by fd, so a half-received line or a half-sent reply is never lost;
- **the world** — `_clients` (`fd → User *`) and `_channel` (`lowercased name → Channel *`), the two maps the Dispatcher reaches through the getters.

<div align="center">
	<h1>THE SERVER CLASS</h1>
</div>

Declared in [`includes/Server.hpp`](../includes/Server.hpp), implemented in [`sources/Server.cpp`](../sources/Server.cpp).

**Private members**

| Member | Type | Role |
| --- | --- | --- |
| `_port` | `const uint16_t` | The port to listen on, given by the CLI |
| `_listenfd` | `int` | The listening socket, `-1` until `SetupSocket()` |
| `_running` | `bool` | The main loop switch, flipped by `Stop()` |
| `_pollfds` | `std::vector<struct pollfd>` | Every fd watched by `poll()`: the listen socket, then one entry per client |
| `_recvbuf` / `_sendbuf` | `std::map<int, std::string>` | Per-fd reception and emission buffers |
| `_clients` | `std::map<int, User *>` | Every connected client, found by his fd |
| `_channel` | `std::map<std::string, Channel *>` | Every existing channel, keyed by its **lowercased** name |
| `_create_at` | `std::string` | Launch date, sent to clients in `003 RPL_CREATED` |
| `_psswd` | `std::string` | The connection password |
| `_dispatcher` | `Dispatcher *` | The command engine, allocated in the constructor |

**Public members**

| Member | Role |
| --- | --- |
| `Server(port, password)` | Records the creation date, allocates the `Dispatcher` (throws on failure) |
| `~Server()` | Deletes the dispatcher, every client and every leftover channel, closes the listen fd |
| `Run()` | The main loop (below), returns when the server stops |
| `Stop()` | Sets `_running` to false — the clean programmatic stop, unused today: shutdown normally comes from a signal |
| `SetupSocket()` | Creates and arms the listening socket, called once by `Run()` |
| `Accept()` | Takes one pending connection into the server |
| `Receive(fd)` / `Send(i)` | The two directions of a client fd |
| `QueueMessage(fd, msg)` | Queues a line for a client and arms `POLLOUT` |
| `Disconnect(i)` | Closes, cleans and forgets a client |
| getters | `getClients()`, `getChannels()`, `getPassword()`, `getCreateAt()`: how the Dispatcher reaches the world |

<div align="center">
	<h1>SOCKET SETUP</h1>
</div>

`SetupSocket()` is the five-step opening, each step having its reason:

1. **`socket(AF_INET, SOCK_STREAM, 0)`** — an IPv4 TCP socket<sup>3</sup>: `SOCK_STREAM` is the reliable ordered stream IRC requires;
2. **`setsockopt(SO_REUSEADDR)`** — allows an immediate restart: without it, `bind()` fails with `EADDRINUSE` while the old socket is still in its TIME_WAIT<sup>5</sup>; it must be set *before* `bind()`, which reads the option;
3. **`fcntl(O_NONBLOCK)`** — non-blocking<sup>4</sup> mode: a mono-threaded server must never freeze on a single fd;
4. **`bind()`** — reserves the port on **every interface** of the machine (`INADDR_ANY`, i.e. `0.0.0.0`); the address is byte-swapped with `htons()`/`htonl()` because network headers are big endian while x86 is little endian;
5. **`listen(SOMAXCONN)`** — passive mode: from now on the kernel performs the TCP handshakes alone and stacks the completed connections in its backlog.

The listen fd is then pushed into `_pollfds` watching `POLLIN`. It never carries IRC data — it only produces new client fds, and `POLLIN` on it means *"a connection waits"*, not *"there are bytes to read"*.

<div align="center">
	<h1>THE EVENT LOOP</h1>
</div>

<div align="center">
	<h2>THE EVENT LOOP WAKE-UP</h2>
</div>

`Run()` first installs its signals:

- **`SIGINT` / `SIGQUIT`** (Ctrl+C, Ctrl+\) — the handler only raises `g_signal`, so the loop stops at a safe point instead of dying mid-write;
- **`SIGPIPE` ignored** — writing on a socket closed by the peer must not kill the server.

Then `SetupSocket()`, a launch log, and the loop itself:

```text
while (_running && !g_signal)
    poll(&_pollfds[0], _pollfds.size(), -1);
```

`poll()` with an infinite timeout **sleeps** until at least one watched fd is ready: no CPU burn, and no client can block another since nothing is ever waited on. A signal interrupts it with `EINTR` — not an error, the `continue` goes back to the loop condition, which now sees `g_signal` and exits.

Any other `poll()` failure, and any `SetupSocket()` failure, throws: the error travels through `Cli::run()` up to the generic `catch` of `main()` ([CLI.md](CLI.md)).

<div align="center">
	<h2>THE EVENT LOOP ROUTING</h2>
</div>

One wake-up, one pass over every fd whose `revents` is non-zero:

```mermaid
flowchart TD
    poll["poll() wakes up: at least one fd is ready"] --> listen{"is it _listenfd ?"}
    listen -- "POLLIN" --> accept["Accept(): new client fd, new User"]
    listen -- "a client" --> out{"POLLOUT set ?"}
    out -- "yes" --> send["Send(i): flush the send buffer"]
    out -- "no" --> recvq{"POLLIN / POLLHUP / POLLERR ?"}
    recvq -- "yes" --> recv["Receive(fd): read once, dispatch each line"]
    recvq -- "no" --> q
    send --> q{"user still alive ? (QUIT)"}
    recv --> q
    q -- "no" --> disc["Disconnect(i), then i--"]
    q -- "yes" --> next["next ready fd"]
    accept --> next
    disc --> next
```
<p align="center"><i>Figure 1: what one wake-up does with each ready fd</i></p>

Two subtleties make this loop correct:

> [!WARNING]
> **`Send()` runs before `Receive()`, and the order is deliberate.** `POLLIN` does not mean "there is data", it means "a `recv()` will not block" — and an EOF is readable. With the half-close<sup>6</sup> of `nc` Ctrl+D (the client stops sending but keeps reading), the same wake-up carries both the EOF and `POLLOUT`: if `Receive()` ran first, `alive` would become false, `Send()` would be skipped, and everything queued for the client would be thrown away with the buffers at `Disconnect()` — the client would wait forever. Serving `POLLOUT` first delivers everything owed before the disconnection is even detected.

> [!NOTE]
> A command can mark its own user as dead (`QUIT`): the `isAlive()` check after the command processing is what turns it into a `Disconnect()` on the same wake-up. And since `Disconnect()` removes the slot `i`, the loop does `i--` so the fd that slid into the slot is not skipped.

<div align="center">
	<h1>CLIENTS</h1>
</div>

A client is an fd plus a `User` object — created on accept, fed by `Receive()`, answered through `Send()`, unlinked and deleted on disconnection:

```mermaid
sequenceDiagram
    participant C as client
    participant S as Server
    C->>S: TCP connect
    Note over S: Accept(): new User, fd watched by poll()
    C->>S: PASS / NICK / USER
    S-->>C: welcome burst 001-004
    C->>S: JOIN #alpha
    S-->>C: : user JOIN #alpha \r\n
    C->>S: PRIVMSG #alpha :hi
    Note over S: rebuilt with the true prefix, queued to every other member
    C->>S: QUIT :bye (or the socket just drops)
    Note over S: broadcastQuit, channels cleanup, User deleted, fd closed
```
<p align="center"><i>Figure 2: the life of a client, from connect to delete</i></p>

<div align="center">
	<h2>CLIENTS ACCEPT</h2>
</div>

`Accept()` takes **one** pending connection — the kernel stacks the others, and `POLLIN` on the listen fd will wake the loop again for the next one. Per new client:

- `accept()` returns the new fd, immediately set **non-blocking** (this does *not* inherit from the listen fd);
- a `User` object is allocated and mapped by fd, its `_fd` set, a log line confirms the arrival;
- on allocation failure, the connection is simply abandoned: log, `close(fd)`, entries removed — never a `send()` here, the subject forbids any `send()`/`recv()` outside a `poll()` wake-up.

<div align="center">
	<h2>CLIENTS RECEIVE</h2>
</div>

`Receive(fd)` reads **once** per wake-up (`recv()` in a 512-byte buffer) and never blocks: no data is not an error, it is simply a quiet wake-up.

- `recv() <= 0` — EOF or error: the return value `false` tells the loop to disconnect;
- the bytes are appended to `_recvbuf[fd]`, then every **complete line** (cut on `\n`) is handed to the dispatcher with `_dispatcher->executeCommand(fd, line)`;
- an incomplete tail stays in the buffer, waiting for the next `recv()`: a command sent in pieces is reassembled across wake-ups.

The `\r` of the CRLF stays in the line — the parsing stage treats it as whitespace ([COMMAND.md](COMMAND.md)).

<div align="center">
	<h2>CLIENTS SEND</h2>
</div>

Sending is deliberately **two steps**, so handlers never touch the network:

1. `QueueMessage(fd, msg)` appends the line to `_sendbuf[fd]` and arms `POLLOUT` on the matching `_pollfds` entry — nothing is sent yet;
2. the next wake-up runs `Send(i)`: `send()` flushes as much as the socket accepts, with `MSG_NOSIGNAL` (a dead peer cannot raise SIGPIPE on us — double belt with the ignored signal).

If the socket only accepts a part, the tail stays in the buffer and the next `POLLOUT` continues — a big broadcast is simply delivered over several wake-ups. Once the buffer is empty, `POLLOUT` is **disarmed**: a permanently armed `POLLOUT` would wake `poll()` in a loop for nothing, since a socket is almost always writable.

<div align="center">
	<h2>CLIENTS DISCONNECTION</h2>
</div>

`Disconnect(i)` closes and forgets a client — and the **order of its steps is the whole point**:

1. `close(fd)` — the socket first;
2. the user is found with `find()`, never `operator[]`, which would recreate the entry;
3. `setAlive(false)` — the user is marked dead before anything else, so whoever holds a pointer on him can check `isAlive()` instead of using it blindly;
4. `_broadcastQuit()` — the `:<prefix> QUIT :<reason>` line is queued to every member of every channel of the user, **before** the unlink: after it, the channels would not remember him anymore. It covers both a `QUIT` command (the reason was stored by the handler) and a dropped connection (the default reason "Client quit"); the user himself does not receive it, and an unregistered user cannot be in a channel anyway;
5. `_cleanupUserChannels()` — the bidirectional unlink: each channel forgets him (`rmMember`, `rmGuest`), he forgets each channel, so nobody keeps a dangling<sup>7</sup> pointer. The joined list is **copied first**, because `removeChannel()` mutates it while we walk through it. A channel left empty is destroyed: deleted and erased from the map — using the **lowercased** name as key, since that is how `JOIN` stores channels, and erasing the raw name of `#Alpha` would miss the real `#alpha` entry and leave a deleted pointer for the next `JOIN`;
6. the `User` is deleted, then every trace erased: `_clients`, `_recvbuf`, `_sendbuf`, and the `_pollfds` slot — which is why the caller does `i--`.

<div align="center">
	<h1>SHUTDOWN</h1>
</div>

The loop exits when `_running` is false or `g_signal` is raised (Ctrl+C). Before returning, `Run()` says goodbye properly: every client still connected receives `ERROR :Server shutting down`, queued then flushed immediately with a direct `Send()` — the loop is over, there will be no other wake-up.

The destructor then frees the world in an order that never leaves a dead pointer behind: the dispatcher, every client (closed, unlinked from his channels, deleted), the channels still in the map — the safety net, a channel can survive its last member's cleanup only through edge cases — and finally the listen fd.

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- poll()<sup>1</sup>: The function that asks the kernel "which of my fds are ready?", sleeping until at least one is — no CPU burn, and no client can block the others.
- fd<sup>2</sup>: File descriptor — the small number the kernel hands back when a socket is opened; here, the identity of a connection.
- socket<sup>3</sup>: The kernel object a connection speaks through; a program reads and writes on it like on a file.
- non-blocking<sup>4</sup>: A socket mode where read and write return immediately instead of waiting for the network.
- TIME_WAIT<sup>5</sup>: The short settling time the kernel keeps after a socket closes, during which the port stays reserved; `SO_REUSEADDR` lets `bind()` ignore it.
- half-close<sup>6</sup>: When a client stops sending but keeps reading (Ctrl+D in `nc`): the server sees an EOF while the client still waits for its answers.
- dangling pointer<sup>7</sup>: A pointer to something already deleted; using it crashes or corrupts memory — the cleanup order exists to prevent exactly that.
