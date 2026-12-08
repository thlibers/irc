
<div align="center">
	<h1>PARSING</h1>
</div>

This documentation explains how one raw line sent by a client becomes a command, parameters and a text: the anatomy of the **Message** class, every edge case it tolerates, and where the parsed result goes once the line has been understood.

A line never arrives alone: `Server::Receive()` cuts the reception buffer on `\n` and hands each complete line to the dispatcher ([SERVER.md](SERVER.md)). The grammar the parse implements is the RFC one, detailed in [IRC.md](IRC.md#message-format). What the parsed line becomes afterwards — the dispatching, the execution, the replies — is covered in [COMMAND.md](COMMAND.md).

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [FROM LINES TO COMMANDS](#from-lines-to-commands)
- [SPECIAL CASES](#special-cases)
- [GLOSSARY](#glossary)


<div align="center">
	<h1>FROM LINES TO COMMANDS</h1>
</div>

`parse()` in one picture:

```mermaid
flowchart TD
    first["the first token"] --> upper["command = uppercased token"]
    upper --> loop{"the next token"}
    loop -- "starts with ':'" --> trail["text = token minus ':' + rest of the line, then stop"]
    loop -- "anything else" --> param["one middle parameter"]
    param --> loop
    trail --> trim["the text is trimmed, the parse is done"]
```
<p align="center"><i>Figure 1: the whole parse of a line, one token at a time</i></p>

The parsed result is what the rest of the pipeline reads: the dispatcher matches `_command` against its handler map, and every command class reads `_parameter` and `_text_message` to do its job ([COMMAND.md](COMMAND.md#dispatching-the-handler-map)). Nothing ever re-reads the raw line — by the time a command runs, the line has become data.

<div align="center">
	<h1>SPECIAL CASES</h1>
</div>

- **Consecutive spaces collapse**: the stream tokenization treats `"JOIN  #a"` and `"JOIN #a"` identically. It also swallows **any whitespace<sup>3</sup>**, including the leftover `\r` of the CRLF, since `Receive()` cuts the lines on `\n` only — no stripping step needed.
- **An empty line is not a command**: a line made of spaces leaves `_command` empty, and the dispatcher returns silently — answering a `421` with an empty command name would confuse every client.
- **An empty trailing parameter is legal**: `"TOPIC #alpha :"` gives an empty `_text_message` (the `:` is stripped, the rest is trimmed at the end of `parse()`) — that is how a topic is cleared.
- **A comma list is NOT split here**: `"JOIN #a,#b"` stays one parameter. The commands that need it call `helper::split()` themselves — a global split would break every positional parameter (`NICK`, `USER`, ...) and misalign the keys of a `JOIN`. `split()` deliberately **keeps empty parts**, so `"JOIN #a,#b ,key1"` keeps its keys aligned with its channels.
- **A line starting with `:`**: a client-supplied prefix (`":alice PRIVMSG ..."`) is tolerated by the RFC but real clients never send one — here it would be uppercased as a command name and fail with `421`. The tolerance is simply not needed.

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- token<sup>1</sup>: One word of a line, i.e. what lies between two separators — here, between two spaces.
- trailing parameter<sup>2</sup>: The last parameter of a message, written after a `:`, the only one allowed to contain spaces.
- whitespace<sup>3</sup>: The invisible characters around words — spaces, tabs, and the `\r` left by the line cutting.
