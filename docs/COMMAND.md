
<div align="center">
	<h1>COMMAND</h1>
</div>

This documentation explains how a command sent by a client is treated: from the parsing (how a line is cut into a command, parameters and a text), through the dispatching (how the right handler is found and guarded), to the execution (how a command object checks, applies and reports), and finally how the numeric reply<sup>1</sup> the server answers with is built and queued.

The whole journey lives between two points of [SERVER.md](SERVER.md): `Server::Receive()` hands one complete line to the dispatcher, and `Server::QueueMessage()` receives every answer ready to be sent. The protocol semantics of each command are in [IRC.md](IRC.md).

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [PARSING](#parsing)
- [DISPATCHING](#dispatching)
	- [DISPATCHING THE HANDLER MAP](#dispatching-the-handler-map)
	- [DISPATCHING REGISTRATION GUARD](#dispatching-registration-guard)
- [THE SHARED CONTEXT](#the-shared-context)
- [EXECUTION](#execution)
	- [EXECUTION THE ACOMMAND HIERARCHY](#execution-the-acommand-hierarchy)
	- [EXECUTION A COMMAND STEP BY STEP](#execution-a-command-step-by-step)
	- [EXECUTION ERRORS](#execution-errors)
- [REPLIES](#replies)
	- [REPLIES NUMERIC CODES](#replies-numeric-codes)
	- [REPLIES BUILDERS](#replies-builders)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>PARSING</h1>
</div>

Once `Server::Receive()` has cut the reception buffer into complete `\r\n` lines, each line is wrapped in a `Message` object, which extracts the command, every parameter and the text message.

```mermaid
flowchart TD
    recv["Server::Receive(): one complete line"] --> msg["Message: the line is parsed"]
    msg --> empty{"empty command ?"}
    empty -- "yes" --> silent["silent: nothing is answered"]
    empty -- "no" --> find{"handler known ?"}
    find -- "no" --> e421["queue 421 ERR_UNKNOWNCOMMAND"]
    find -- "yes" --> guard{"user registered ?"}
    guard -- "no" --> e451["queue 451 ERR_NOTREGISTERED"]
    guard -- "yes" --> run["the handler runs a command class"]
    run --> ctx["shared context: broadcasts + exit_code"]
    ctx --> drain["dispatcher queues every broadcast"]
    drain --> code{"exit_code > 0 ?"}
    code -- "yes" --> build["replies::build(code) queued to the sender"]
    code -- "no" --> done["done: POLLOUT will flush"]
    e421 --> done
    e451 --> done
    build --> done
```
<p align="center"><i>Figure 1: the journey of one line, from Receive() to the send buffers</i></p>

`Message` never exists unparsed: its constructor reads the line token<sup>2</sup> by token, uppercasing the first one into the command — that is what makes `privmsg` and `PRIVMSG` the same command — storing every following token as one middle parameter, until a token starting with `:` opens the trailing parameter<sup>3</sup>, the only one allowed to contain spaces. `"PRIVMSG #alpha :hello everyone"` parses into the command `PRIVMSG`, the parameter `#alpha`, the text `hello everyone`.

> [!NOTE]
> The full anatomy of the `Message` class and every edge case it tolerates — consecutive spaces, the leftover `\r`, empty lines, comma lists — is detailed in [PARSING.md](PARSING.md).

<div align="center">
	<h1>DISPATCHING</h1>
</div>

Once the line is parsed, the `Dispatcher` looks up the command name in its handler map<sup>4</sup> and calls the handler<sup>6</sup> associated with it.

Declared in [`includes/Dispatcher.hpp`](../includes/Dispatcher.hpp), implemented in [`sources/Dispatcher.cpp`](../sources/Dispatcher.cpp).

<div align="center">
	<h2>DISPATCHING THE HANDLER MAP</h2>
</div>

The map is filled once, in the constructor:

```text
_handler["PASS"]    = &Dispatcher::_handlerPass;      _handler["JOIN"]    = &Dispatcher::_handlerJoin;
_handler["NICK"]    = &Dispatcher::_handlerNick;      _handler["PART"]    = &Dispatcher::_handlerPart;
_handler["USER"]    = &Dispatcher::_handlerUser;      _handler["NAMES"]   = &Dispatcher::_handlerNames;
_handler["PING"]    = &Dispatcher::_handlerPing;      _handler["MODE"]    = &Dispatcher::_handlerMode;
_handler["QUIT"]    = &Dispatcher::_handlerQuit;       _handler["TOPIC"]   = &Dispatcher::_handlerTopic;
_handler["CAP"]     = &Dispatcher::_handlerCap;       _handler["KICK"]    = &Dispatcher::_handlerKick;
_handler["PRIVMSG"] = &Dispatcher::_handlerPrivmsg;
```

The value type is a `Handler`: a **pointer to a member function**<sup>5</sup> of the Dispatcher itself. `executeCommand(fd, raw_message)` is the only public door, and it always follows the same order:

1. the `User` is found by his fd (an fd without a `User` is an improbable case, ignored);
2. the shared context is **cleared**, then **seeded** with the identity of the sender *before* the handler runs — without it every reply would go out with an empty `<client>` field and clients like irssi would reject the welcome burst;
3. the line is wrapped in a `Message`; an empty command stops here;
4. `_getHandler()` looks the command up — unknown name: `421 ERR_UNKNOWNCOMMAND` queued, return;
5. the **registration guard** (below) — unregistered user, protected command: `451 ERR_NOTREGISTERED` queued, return;
6. the handler runs and returns the filled context;
7. the dispatcher restores the server creation date into it (`003` needs it);
8. every queued broadcast<sup>7</sup> is sent with `QueueMessage()`;
9. if the context carries a final `exit_code > 0`, its numeric is built and queued to the sender.

So a command has **two ways to answer**: arbitrary lines to arbitrary users (the broadcasts, drained by the dispatcher), plus at most **one final numeric** to the sender. Two commands bypass even that: `PING` and `CAP` answer with lines that are not numerics (`PONG`, `CAP * LS :`) — their handlers queue them directly, since nothing that is not a numeric can pass through `replies::build()`.

<div align="center">
	<h2>DISPATCHING REGISTRATION GUARD</h2>
</div>

A `User` carries three registration bits ([`includes/User.hpp`](../includes/User.hpp)):

```text
PASSWD_SUPPLIED = 0b001        NICK_SUPPLIED = 0b010        USR_SUPPLIED = 0b100
REGISTER = PASSWD_SUPPLIED | NICK_SUPPLIED | USR_SUPPLIED
```

Until the three bits are up, only six commands are accepted: `PASS`, `NICK`, `USER`, `CAP`, `PING` and `QUIT` (the `isRegistrationCommand()` whitelist). Anything else gets `451 ERR_NOTREGISTERED`.

The guard reads the flags **at dispatch time**: once a command has completed the registration, the next command on the same fd is already dispatched as a full user.

<div align="center">
	<h1>THE SHARED CONTEXT</h1>
</div>

One struct is the backbone of the whole pipeline: `s_handler_info`, declared in [`includes/namespace/commands.hpp`](../includes/namespace/commands.hpp). The Dispatcher owns a single instance; every command holds a **reference** to it and writes its answers inside; the dispatcher reads it back once the handler returns.

| Field | Type | Content |
| --- | --- | --- |
| `broadcasts` | `std::vector<s_broadcast>` | The queued lines: each entry is a `User *target_ptr` plus a ready to send `message_to_send` (CRLF included) |
| `user` | `s_user` | The reply fields of the sender (below) |
| `exit_code` | `uint16_t` | The final numeric, `0` = nothing to send |

And `s_user` groups everything the reply builders need:

| Field | Content |
| --- | --- |
| `nick` | The sender's nick — `"*"` until `NICK` has been received (`rpl::client()`) |
| `username` | The sender's username |
| `host` | Always `SERVER_NAME`: there is a single server here |
| `date` | The server creation date, needed by `003` |
| `command` | The command name that triggered the reply |
| `target` | The faulty nick / channel, needed by `401`, `432`, `433`, ... |
| `snapshot_registration` | The registration flags **as they were before the command** |
| `fd` | The sender's fd |

```mermaid
sequenceDiagram
    participant D as Dispatcher
    participant C as command class
    D->>D: clear the context, seed it with the sender
    D->>C: run(): the command holds a reference to it
    C->>C: checks, effects, _makeReturnInfo(code, target)
    C->>C: queue broadcast lines into broadcasts
    C-->>D: the filled context
    D->>D: drain the broadcasts, build the exit_code
```
<p align="center"><i>Figure 2: one round trip of the shared context, owned by the dispatcher</i></p>

The `snapshot_registration` field is what lets the welcome burst fire exactly once: the flags are snapshotted **before** the command runs, so comparing the snapshot with the flags *after* the command tells whether **this** command just completed the registration.

<div align="center">
	<h1>EXECUTION</h1>
</div>

The handler returns a context filled by a **command object**: the `run()` of a class inheriting from `ACommand`, in the `command::` namespace.

<div align="center">
	<h2>EXECUTION THE ACOMMAND HIERARCHY</h2>
</div>

`ACommand` ([`sources/namespace/command/ACommand.cpp`](../sources/namespace/command/ACommand.cpp)) is a pure abstract base: it holds the sender (`_user`), the parsed line (`_message`), the shared context (`_handler_info`), and two protected helpers:

- **`_makeReturnInfo(code, target = "")`** — refreshes the sender identity in the context *at the exact moment of the return* (the errors are reported before any change, the successes after them), preserves the creation date, sets `exit_code` and `target`, and returns the context. It is how a command says "done, answer this";
- **`_addToBroadcast(User &)` / `_addToBroadcast(Channel &, exclude)`** — queue a ready line for one user, or the same line for every member of a channel, minus one excluded member (the sender of a `PRIVMSG`, for example).

Every command inherits from it and adds only the references it needs:

| Class | Extra references | Role |
| --- | --- | --- |
| `Pass` | the server password | Checks `PASS`, sets its flag |
| `Nick` | the user map | Checks availability (`433`), sets the nick and its flag |
| `User` | — | Checks `USER`, sets username / real name and its flag |
| `Ping` / `Quit` / `Cap` | — | Keep-alive, disconnection, capability negotiation |
| `Privmsg` | user map + channel map | Relays to a user or a channel, comma lists included |
| `Join`, `Part`, `Names`, `Mode`, `Topic`, `Kick` | the channel map | Everything channel related |

<div align="center">
	<h2>EXECUTION A COMMAND STEP BY STEP</h2>
</div>

Every `run()` follows the same anatomy — here is `Pass` ([`sources/namespace/command/user/Pass.cpp`](../sources/namespace/command/user/Pass.cpp)):

1. **guards first, in the cheapest order** — already registered: `462`; missing parameter: `461`; wrong password: `464`. Every guard is a plain `return _makeReturnInfo(code)`: no change has been made yet, and the reported identity is the pre-command one;
2. **the snapshot** — `snapshot_registration` records the flags before anything moves;
3. **the effect** — `setFlag(PASSWD_SUPPLIED)`;
4. **"did I just complete the registration ?"** — the snapshot says the user was not registered, the flags say he now is: this command was the third bit. The welcome burst is queued **to the user himself** as broadcasts: `001`, `002`, `003`, `004`, `005`, then `422 ERR_NOMOTD`.

That last step exists in `Pass`, `Nick` and `User` alike: **whichever of the three completes the trio sends the burst**, wherever the client started (`PASS` before `USER`, `USER` before `NICK`, ...). No one else ever sends it, so it is never sent twice.

A multi-target command shows the other answering style — `Part` splits its comma list with `helper::split()`, answers **per channel** by queuing each reply as a broadcast (`403` for an unknown channel, `442` when not a member, the `PART` echo to every member), and returns `_makeReturnInfo(0)`: the answers are already queued, the final numeric stays silent.

<div align="center">
	<h2>EXECUTION ERRORS</h2>
</div>

`ACommand` declares a nested `FailedExec` exception — a code, a message, an optional `%s` formatting — but **no command throws it today**: it is a declared design hook, nothing more. Looking for exceptions in the command flow would be a dead end.

The real error path is entirely **data-driven**: a failing guard returns `_makeReturnInfo(code, target)` — most of the time `code` alone, with `target` for the numerics that echo the faulty nick or channel (`432`, `433`, `401`, ...). The code travels back through the context, the dispatcher hands it to `replies::build()`, and the numeric is queued. No stack unwinding, no `try`/`catch` anywhere in the command pipeline.

Since guards return early and no command reports two codes, the single `exit_code` is unambiguous; when a command needs several answers, it uses the broadcasts instead.

<div align="center">
	<h1>REPLIES</h1>
</div>

The server never answers with a plain sentence: it always sends a numeric reply<sup>1</sup>, built as one ready to send line.

<div align="center">
	<h2>REPLIES NUMERIC CODES</h2>
</div>

Every code of the IRC vocabulary is defined as a number in [`includes/irc.hpp`](../includes/irc.hpp): `RPL_WELCOME 001`, `ERR_NICKNAMEINUSE 433`, and a hundred others. The ranges are the standard ones — `001–004` the welcome burst, `3xx` the command replies, `4xx`/`5xx` the errors — and the semantics of each code are detailed in [IRC.md](IRC.md).

The codes **wired into `replies::build()`** today:

| Family | Codes |
| --- | --- |
| Welcome burst | `001` `002` `003` `004` `005`, `422 ERR_NOMOTD` |
| Registration errors | `431` `432` `433` `461` `462` `464` `468` `451` |
| Command / PRIVMSG errors | `401` `404` `411` `412` `421` `476` |
| PING / CAP errors | `409` `402` `410` |

The channel codes (`324`, `331`/`332`, `341`, `353`/`366`, `442`, `475`, `482`, ...) are **not** in the switch: the channel commands build them directly with the `rpl::`/`err::` builders and queue them as broadcasts — one `MODE #a,#b` must be able to answer twice.

<div align="center">
	<h2>REPLIES BUILDERS</h2>
</div>

All the builders live in [`includes/namespace/Replies.hpp`](../includes/namespace/Replies.hpp), in three namespaces:

- **`rpl::`** — the success builders, and the two assembly bricks: `code()` turns a number into its 3-digit padded form (`RPL_WELCOME` → `"001"`), and `build()` assembles the final line: `":ircserv <code> <client> <params>\r\n"`. `client()` returns the nick, or `"*"` while the client has none — that is what keeps every pre-registration error well formed;
- **`err::`** — the error builders, one function per code, plus the two non-numeric specials: `pong()` (the `PONG` echo) and `capLine()` (the `CAP * LS/LIST/NAK` lines), both built by hand because they carry no numeric at all;
- **`replies::`** — imports both, and holds the big `build(code, s_handler_info)` switch: code plus context in, complete line out, `""` for an unknown code (nothing is sent).

Two rules explain the shape of this header:

> [!NOTE]
> **Functions, not macros**: `irc.hpp` already defines `RPL_WELCOME` and friends as plain numbers — a function-like macro of the same name would be a redefinition, an error under `-Werror`. And every function is `inline`, so several `.cpp` files can include the header without a "multiple definition" at link time.

The exact parameter orders follow [modern.ircdocs.horse](https://modern.ircdocs.horse/#numerics) — the reference irssi, WeeChat and HexChat are tested against. `004` announces the channel modes of the server (`iklot`), and `005 RPL_ISUPPORT` describes its capabilities (`CHANTYPES=#&`, `PREFIX=(o)@`, `CHANMODES=,k,l,it`).

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- numeric reply<sup>1</sup>: The 3 digits code the server sends instead of a plain sentence, so every client understands it the same way (001 = welcome, 433 = nickname already used...).
- token<sup>2</sup>: One word of a line, i.e. what lies between two separators — here, between two spaces.
- trailing parameter<sup>3</sup>: The last parameter of a message, written after a `:`, the only one allowed to contain spaces.
- map<sup>4</sup>: A container that works like a drawer cabinet: give it a key (here a command name) and it hands back the value stored with it (here the function to call).
- member function pointer<sup>5</sup>: A pointer that stores "call this method, on the object I give you" — it is what the handler map holds instead of copying code around.
- handler<sup>6</sup>: The dispatcher's function launched when its command arrives, in charge of building the command object and returning its result.
- broadcast<sup>7</sup>: A line queued not for the sender but for other users — every member of a channel, or one specific user.
