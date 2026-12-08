
<div align="center">
	<h1>IRC</h1>
</div>

This document explains the IRC (Internet Relay Chat) protocol as standardized by **RFC 1459** and refined by **RFC 2812**, from the point of view of the **server**.

> [!NOTE]
> This page describes the protocol itself. How *our* server implements it is covered in [SERVER.md](SERVER.md) (networking, `poll()`) and [COMMAND.md](COMMAND.md) (parsing, dispatching, replies).

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [OVERVIEW](#overview)
	- [OVERVIEW WHAT IRC IS](#overview-what-irc-is)
	- [OVERVIEW THE RFC NETWORK MODEL](#overview-the-rfc-network-model)
- [CLIENTS](#clients)
- [MESSAGE FORMAT](#message-format)
	- [MESSAGE FORMAT THE PREFIX](#message-format-the-prefix)
	- [MESSAGE FORMAT THE TRAILING PARAMETER](#message-format-the-trailing-parameter)
	- [MESSAGE FORMAT LIMITS](#message-format-limits)
- [CONNECTION LIFECYCLE](#connection-lifecycle)
	- [CONNECTION LIFECYCLE REGISTRATION](#connection-lifecycle-registration)
	- [CONNECTION LIFECYCLE THE WELCOME BURST](#connection-lifecycle-the-welcome-burst)
	- [CONNECTION LIFECYCLE KEEPING THE CONNECTION ALIVE](#connection-lifecycle-keeping-the-connection-alive)
	- [CONNECTION LIFECYCLE DISCONNECTION](#connection-lifecycle-disconnection)
- [CHANNELS](#channels)
	- [CHANNELS NAMES AND CREATION](#channels-names-and-creation)
	- [CHANNELS CHANNEL OPERATORS](#channels-channel-operators)
	- [CHANNELS CHANNEL MODES](#channels-channel-modes)
	- [CHANNELS THE TOPIC](#channels-the-topic)
- [COMMANDS](#commands)
- [BROADCASTING](#broadcasting)
- [NUMERIC REPLIES](#numeric-replies)
	- [NUMERIC REPLIES FORMAT](#numeric-replies-format)
	- [NUMERIC REPLIES COMMON CODES](#numeric-replies-common-codes)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>OVERVIEW</h1>
</div>

<div align="center">
	<h2>OVERVIEW WHAT IRC IS</h2>
</div>

IRC is a real-time text chat protocol<sup>1</sup> created in 1988 by Jarkko Oikarinen at the University of Oulu (Finland). Everything exchanged is **short lines of text terminated by CRLF<sup>2</sup>**, carried over a TCP connection — port **6667** is the historical convention, and our server takes its port as a command line argument.

The specification history matters here:

- **RFC 1459** (May 1993) — the original protocol document;
- **RFC 2812** (April 2000) — the revised *client* protocol, the reference this project follows where the two documents differ.

The core idea is in the name: **relay**. A client never talks to another client directly — everything goes through a server whose whole job is to *receive a line, decide who needs it, and forward it*. A server is therefore mostly a big router with rules.

<div align="center">
	<h2>OVERVIEW THE RFC NETWORK MODEL</h2>
</div>

The RFCs describe servers that can also **link to each other** (server-to-server connections, RFC 2810/2813) to form a tree-shaped network spanning many machines, with messages hopping from server to server.

This project implements the **simplest valid subset**: **one standalone server, many clients, no server-to-server links**. Nothing changes for the client protocol — a client never sees the difference — but every notion tied to multi-server relaying (`CONNECT`, `SQUIT`, server hops) is simply out of scope.

<div align="center">
	<h1>CLIENTS</h1>
</div>

A "client" is whatever program opens a TCP connection to the server and speaks the lines described in this document. Many exist: graphical ones (HexChat), terminal ones (Irssi, WeeChat), and even a bare `nc <host> <port>` where you type the protocol by hand. They all differ in comfort and features, but **on the wire they are identical**, and the server treats them all the same: a socket plus a registration<sup>6</sup> state.

From the server's point of view, knowing *which* client is connected is neither possible nor useful — it only parses lines and answers.

<div align="center">
	<h1>MESSAGE FORMAT</h1>
</div>

Both directions use **one grammar** (RFC 2812 §2.2):

```text
<message> ::= [':' <prefix> ' '] <command> [' ' <parameter>]... [' :' <trailing>] CRLF
<prefix>  ::= <servername> | <nick> ['!' <user>] ['@' <host>]
<command> ::= <letter> { <letter> } | <digit> <digit> <digit>
```

Example line, with each part named:

```text
:alice!alice@localhost PRIVMSG #alpha :hello everyone
```

- **prefix<sup>3</sup>** — `alice!alice@localhost`: who the line comes from;
- **command** — `PRIVMSG`: what is asked, always case insensitive (`privmsg` is the same command). A command is either a word or the three digits of a numeric reply<sup>5</sup>;
- **parameter** — `#alpha`: a middle parameter, never containing a space;
- **trailing parameter<sup>4</sup>** — `hello everyone`: the last one, written after a `:`, spaces allowed.

Two parsing rules the RFC insists on: several consecutive spaces count as **one** separator, and an empty line is silently ignored.

> [!NOTE]
> More information on how the received messages are parsed is in the file [PARSING.md](PARSING.md)

<div align="center">
	<h2>MESSAGE FORMAT THE PREFIX</h2>
</div>

The prefix is the optional head of a line, starting with `:`. It has two shapes:

- `:nick!user@host` — identifies a **user**;
- `:ircserv` — the **server itself** (numeric replies, `PONG`, `CAP`...).

Lines from clients to the server usually carry **no prefix at all** (it is allowed, but the server must ignore it). Lines from the server to clients always carry a prefix — and the server builds it **from its own records**, never from what the client wrote: that is how Bob's client knows a `PRIVMSG` came from alice and cannot be forged.

<div align="center">
	<h2>MESSAGE FORMAT THE TRAILING PARAMETER</h2>
</div>

Only the **last** parameter may be written after a `:`, and it is the only one allowed to contain spaces. That is where message bodies, topics and quit reasons live:

```text
PRIVMSG #alpha :hello everyone        "hello everyone" is one parameter
TOPIC #alpha :welcome to #alpha       the whole topic is one parameter
```

An **empty** trailing parameter is legal (`TOPIC #alpha :` clears the topic). A `:` inside a middle parameter would break the parsing, which is why the RFC forbids a middle parameter from *starting* with `:`.

<div align="center">
	<h2>MESSAGE FORMAT LIMITS</h2>
</div>

| Limit | Value | Meaning |
| --- | --- | --- |
| Line length | **512 bytes**, CRLF included | A longer line must not be sent; a server receiving one may truncate it |
| Parameters | **15** maximum | Counting the trailing parameter |
| Forbidden bytes | `NUL`, `CR`, `LF` | Cannot appear inside a line |

> [!WARNING]
> The 512-byte budget **includes** the two bytes of the CRLF: the actual payload is at most 510 characters.

<div align="center">
	<h1>CONNECTION LIFECYCLE</h1>
</div>

A connection goes through three states: **unknown** (a bare TCP socket), **registered** (a known user), **closed**. A TCP connection is *not* a user yet — the handshake below is what turns one into the other.

<div align="center">
	<h2>CONNECTION LIFECYCLE REGISTRATION</h2>
</div>

A client becomes a user by sending, in order:

1. `PASS <password>` — the connection password, **required here** and checked against the server's own (`464` on mismatch);
2. `NICK <nick>` — the requested nickname<sup>7</sup>, unique (`431` missing, `432` forbidden characters, `433` already in use);
3. `USER <user> <mode> <unused> :<realname>` — the username and real name.

Once the trio is accepted, the connection is registered and gains a `nick!user@host` identity. The rules that guard it:

- Any command sent **before** registration completes fails with `451` (except `PASS`, `NICK`, `USER`, `CAP` and `QUIT`);
- A second registration attempt (`PASS`/`USER` again) fails with `462`;
- A valid nickname starts with a letter or one of the specials `[ ] \ ` _ ^ { | }`, followed by letters, digits, specials or `-` (nine characters maximum in the RFC).

> [!NOTE]
> Real clients open with `CAP LS 302` and close with `CAP END` — a modern **capability negotiation<sup>8</sup>** prelude (IRCv3, not in the RFCs) so they can discover optional extensions. The server answers with an empty capability list and waits; registration then proceeds normally.

<div align="center">
	<h2>CONNECTION LIFECYCLE THE WELCOME BURST</h2>
</div>

Right after registration the server sends a fixed sequence of replies — the welcome burst — of which `001` is the one every client waits for:

```mermaid
sequenceDiagram
participant A as alice
participant I as ircserv

A->>I: PASS Really_hard_password
A->>I: NICK alice
A->>I: USER alice 0 * :Alice
I->>A: :ircserv 001 alice :Welcome to the IRC Network alice
I->>A: :ircserv 002 alice :Your host is ircserv
I->>A: :ircserv 003 alice :This server was created ...
I->>A: :ircserv 004 alice ircserv <version> <usermodes> <chanmodes>
```

<div align="center">
	<h2>CONNECTION LIFECYCLE KEEPING THE CONNECTION ALIVE</h2>
</div>

`PING` / `PONG` is the keep-alive of IRC. Either side may send `PING <token>` and the other side must echo the token back in a `PONG`:

```text
C: PING abc123
S: :ircserv PONG ircserv :abc123
```

A client that stops answering pings is considered dead and gets closed by the server; a client may also ping the server to check the link.

<div align="center">
	<h2>CONNECTION LIFECYCLE DISCONNECTION</h2>
</div>

`QUIT [:<reason>]` closes the connection cleanly:

- The quit is broadcast<sup>12</sup> to every channel<sup>9</sup> the user was in, so members see the user leave;
- The server then closes the socket (it may send an `ERROR` line first).

An abruptly dropped TCP connection (crash, network cut) must lead to the **same** cleanup: the server notices the closed socket and frees the nickname and channel memberships exactly as if a `QUIT` had been sent.

<div align="center">
	<h1>CHANNELS</h1>
</div>

<div align="center">
	<h2>CHANNELS NAMES AND CREATION</h2>
</div>

A channel<sup>9</sup> is a chat room identified by a name starting with one of `#`, `&`, `+` or `!` (no spaces, no commas, at most 200 characters — RFC 2811). `#` is the everyday form, and the only one clients normally meet.

Channels have **no owner and no configuration**: a channel exists only because members are in it. The first `JOIN` **creates** the channel and its joiner becomes channel operator<sup>10</sup>; the channel **disappears** when the last member `PART`s. Two users joining `#alpha` on the same server are, by construction, in the same room.

<div align="center">
	<h2>CHANNELS CHANNEL OPERATORS</h2>
</div>

The channel operator<sup>10</sup> (shown as `@` in listings) manages the channel: `KICK`, `INVITE`, changing the topic when `+t`, and changing modes<sup>11</sup>. Operator rights are per-channel — being `@` in `#alpha` grants nothing in `#beta` — and are distinct from the server-wide "IRC operators" of the RFC, which this server does not have.

```text
S: :ircserv 353 alice = #alpha :@alice bob
```

Above, `@alice` is the operator, `bob` a plain member (`NAMES` listing).

<div align="center">
	<h2>CHANNELS CHANNEL MODES</h2>
</div>

A mode<sup>11</sup> is a one-letter switch on a channel, toggled with `MODE` and visible with a bare `MODE #alpha` query. RFC 2811 defines a full set (`o p s i t n m l b v k`); this server implements the five required by the subject:

| Mode | Name | Effect |
| --- | --- | --- |
| `i` | invite-only | `JOIN` refused (`473`) unless the user was `INVITE`d first |
| `t` | topic lock | only operators may change the topic |
| `k` | key | `JOIN` requires the exact key (`475`) |
| `o` | operator | grants or removes operator rights on a member |
| `l` | limit | `JOIN` refused (`471`) once the channel holds N members |

```text
MODE #alpha +k secret     set the channel key
MODE #alpha -i            open the channel again
MODE #alpha +o bob        make bob an operator
```

Guards: the sender must be an operator (`482`), an unknown mode letter fails (`472`), and a `+k` without a key argument is a parameter error (`461`).

<div align="center">
	<h2>CHANNELS THE TOPIC</h2>
</div>

Every channel carries a topic, empty by default. A bare `TOPIC #alpha` queries it — the server answers `331` (no topic set) or `332` (the topic) — while `TOPIC #alpha :text` sets it, and the change is broadcast to every member. Setting a topic on a `+t` channel without operator rights fails with `482`.

<div align="center">
	<h1>COMMANDS</h1>
</div>

The commands this server understands, with what each one asks of the server:

| Command | Parameters | What the server must do |
| --- | --- | --- |
| `PASS` | `<password>` | Check the connection password, before anything else |
| `NICK` | `<nick>` | Set or change the nickname, checking uniqueness |
| `USER` | `<user> <mode> <unused> :<realname>` | Complete registration with username and real name |
| `JOIN` | `<channels> [<keys>]` | Add the user to each channel, creating it if needed |
| `PART` | `<channels> [:<reason>]` | Remove the user from each channel |
| `PRIVMSG` | `<target> :<text>` | Relay the text to one user or to every member of a channel |
| `NOTICE` | `<target> :<text>` | Same as `PRIVMSG`, but never answered automatically |
| `INVITE` | `<nick> <channel>` | (ops) Invite a user, letting them bypass `+i` |
| `KICK` | `<channel> <user> [:<comment>]` | (ops) Eject a user from the channel |
| `TOPIC` | `<channel> [:<topic>]` | Read or set the channel topic |
| `MODE` | `<channel> <+/-> <modes>` | Read or change the channel modes |
| `NAMES` | `[<channel>]` | List the members of a channel, `@` marking operators |
| `PING` / `PONG` | `<token>` | Keep-alive exchange |
| `QUIT` | `[:<reason>]` | Leave every channel and close the connection |

`NOTICE` deserves its one-line rule: unlike `PRIVMSG`, it must **never** trigger an automatic reply (no error, no away notice) — it exists so clients can talk without risking a reply loop.

> [!NOTE]
> The RFCs define many more commands (`WHO`, `WHOIS`, `LIST`, `MOTD`, `OPER`...). A server is free to implement a subset; anything it does not recognize fails with `421`.

<div align="center">
	<h1>BROADCASTING</h1>
</div>

Broadcast<sup>12</sup> is the heart of the server: **one line comes in, several identical lines go out**, each rebuilt with the true author prefix. The rules:

- `PRIVMSG #chan :text` — to every member of the channel **except the author**;
- `JOIN`, `PART`, `KICK`, `TOPIC`, `MODE` — to every member, **the author included**: the author's own client needs that echo to confirm the effect;
- `QUIT` — to every channel the user was a member of;
- `PRIVMSG nick :text` — to that user only.

```mermaid
sequenceDiagram
    participant alice
    participant ircserv
    participant bob
    alice->>ircserv: PRIVMSG #alpha :hi
    Note over ircserv: prefix rebuilt from its own records
    ircserv->>bob: :alice!alice@localhost PRIVMSG #alpha :hi
```
<p align="center"><i>Figure 1: a PRIVMSG sent to #alpha, relayed to every other member with the author's true prefix</i></p>

Note how the outgoing line is not the incoming one: the server **rewrites the prefix** from its own records (`:alice!alice@localhost`) — a client can never impersonate someone else.

<div align="center">
	<h1>NUMERIC REPLIES</h1>
</div>

<div align="center">
	<h2>NUMERIC REPLIES FORMAT</h2>
</div>

The server almost never answers with plain text: it answers with a **three-digit code**, always shaped the same way:

```text
:ircserv <code> <nick> [params]
```

Numeric reply<sup>5</sup> codes are grouped by range:

- `001–004` — the welcome burst;
- `2xx` — statistics and server queries;
- `3xx` — successful command replies (topic, names list...);
- `4xx` and up — errors.

The point of codes is universality: every client, in every language, understands `433` the same way. A client meeting an unknown code should simply ignore it.

<div align="center">
	<h2>NUMERIC REPLIES COMMON CODES</h2>
</div>

The codes this server actually relies on:

| Code | Name | Sent when |
| --- | --- | --- |
| `001` | `RPL_WELCOME` | Registration complete |
| `324` | `RPL_CHANNELMODEIS` | Answer to a `MODE <channel>` query |
| `331` / `332` | `RPL_NOTOPIC` / `RPL_TOPIC` | Answer to a `TOPIC` query |
| `341` | `RPL_INVITING` | The invite was registered |
| `353` / `366` | `RPL_NAMREPLY` / `RPL_ENDOFNAMES` | The `NAMES` list, then its end |
| `403` | `ERR_NOSUCHCHANNEL` | The channel does not exist |
| `410` | `ERR_INVALIDCAPCMD` | Malformed `CAP` (IRCv3) |
| `421` | `ERR_UNKNOWNCOMMAND` | Command not implemented |
| `431` / `432` / `433` | — | Nickname missing / forbidden / already used |
| `442` | `ERR_NOTONCHANNEL` | The user is not in that channel |
| `443` | `ERR_USERONCHANNEL` | The invited user is already inside |
| `451` | `ERR_NOTREGISTERED` | Command sent before registration |
| `461` | `ERR_NEEDMOREPARAMS` | A required parameter is missing |
| `462` | `ERR_ALREADYREGISTRED` | Registration attempted twice |
| `464` | `ERR_PASSWDMISMATCH` | Wrong connection password |
| `471` / `473` / `475` | — | `JOIN` refused: full / invite-only / bad key |
| `482` | `ERR_CHANOPRIVSNEEDED` | The command needs operator rights |

The full list lives in [`includes/irc.hpp`](../includes/irc.hpp) as `RPL_` / `ERR_` defines; how a reply is built and sent is detailed in [COMMAND.md](COMMAND.md).

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- protocol<sup>1</sup>: The common rules two programs agree on so that what one sends always makes sense to the other.
- CRLF<sup>2</sup>: The two characters `\r` (carriage return) and `\n` (line feed) that terminate every IRC line.
- prefix<sup>3</sup>: The optional head of a line, starting with `:`, that says who it comes from (`nick!user@host` or the server's name).
- trailing parameter<sup>4</sup>: The last parameter of a message, written after a `:`, and the only one allowed to contain spaces.
- numeric reply<sup>5</sup>: The three-digit code the server answers with instead of a plain sentence, so every client understands it identically.
- registration<sup>6</sup>: The `PASS` / `NICK` / `USER` handshake that turns a bare TCP connection into a known user.
- nickname<sup>7</sup>: The public name a user picks with `NICK`, the only identity other users ever see.
- capability negotiation<sup>8</sup>: A modern (non-RFC) prelude where clients ask `CAP LS` which extensions the server supports, and end it with `CAP END`.
- channel<sup>9</sup>: A chat room named after `#`, created by the first `JOIN` and destroyed when the last member leaves.
- channel operator<sup>10</sup>: The member holding the `@` rights on a channel: kick, invite, topic and modes.
- mode<sup>11</sup>: A one-letter switch on a channel (`i`, `t`, `k`, `o`, `l`), toggled with `MODE`.
- broadcast<sup>12</sup>: Sending one identical line to every member of a channel — the server's main relay job.
