
<div align="center">
	<h1>SCRIPT</h1>
</div>

This documentation document how provided ft_irc script can be used

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [Talkative](#talkative)
	- [Usage](#usage)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>TALKATIVE</h1>
</div>

This script written in python3 create n bots that will talk on a choosen channel. The script create a TUI say if one of the bots is connected or how many message have been send/recieve.

<div align="center">
	<h2>Usage</h2>
</div>

The script require `uv`, you can go the [official Astra website](https://docs.astral.sh/uv/#installation) or use this shell command `curl -LsSf https://astral.sh/uv/install.sh | sh`
> [!NOTE]
> After installing uv, you may be needed to add `$HOME/.bun/bin` to your $PATH environment variable <br>
> `export PATH="$PATH:$HOME/.bun/bin"`

1. Go on the Talkative directory
```sh
cd ./script/talkative
```
2. Create a python virtual environment if not xist
```
uv venv
```
3. Launch the virtual environment
```sh
# While using zsh/bash
source .venv/bin/activate
# While using fish
source .venv/bin/activate.fish
```
4. Launch the script
```sh
uv run ./src/main.py -n {THE NUMBER OF BOT} --host {DOMAIN/IP ADDRESS OF THE IRC SERVER} --port {THE PORT NUMBER OF THE SERVER} -p {THE PASSWORD TO ACCESS TO THE SERVER}
# e.g
uv run ./src/main.py -n 10 --host 127.0.0.1 --port 6667 -p password
```

<div align="center">
	<h1>GLOSSARY</h1>
</div>

Each entry is a single line in the format `Notion<sup>index</sup>: short definition`:

<!-- An entry stays short: one or two lines maximum. If an explanation needs more, it probably deserves its own section in the body. -->
- anchor<sup>1</sup>: The invisible target a link points to. On this page, the SUMMARY links jump to section anchors.
- poll()<sup>2</sup>: A function that asks the system "tell me which client has something to say", so the server can sleep instead of checking every client in a loop.
