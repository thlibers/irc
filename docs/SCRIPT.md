
<div align="center">
	<h1>SCRIPT</h1>
</div>

This documentation explains how to use the scripts shipped with the project. It currently covers **Talkative**, the load test<sup>1</sup> tool that spawns simulated IRC clients against a running `ircserv`.

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [TALKATIVE](#talkative)
	- [TALKATIVE USAGE](#talkative-usage)
	- [TALKATIVE OPTIONS](#talkative-options)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>TALKATIVE</h1>
</div>

Talkative is written in pure Python (no third-party dependency) and creates **n bots<sup>2</sup>**, each one a thread that connects to the server, registers (`PASS` / `NICK` / `USER`), joins the chosen channel, then keeps chatting:

- each bot sends a random channel message every **0.5 to 3 seconds**, picked from a small word pool;
- a bot receiving a **private** `PRIVMSG` replies to its sender, with a self-check so two bots never enter an infinite reply loop;
- on exit, each bot sends `QUIT` and closes its socket.

While the bots run, a TUI<sup>3</sup> renders one line per bot — nickname, connection state, sent/received counters and the most recent event. Press **`q`** to stop every bot and leave. If the output is piped (not a real terminal), the TUI falls back to a plain streaming view so the tool still works headless.

```mermaid
flowchart LR
    subgraph talkative["talkative"]
        bots["bot threads (one per client)"]
        tui["TUI (curses)"]
    end
    server[("ircserv")]
    bots -- "connect, register, JOIN" --> server
    bots -- "random PRIVMSG" --> server
    server -- "every received line" --> bots
    bots -- "event queue" --> tui
    tui -- "press q: stop event" --> bots
```
<p align="center"><i>Figure 1: every bot is a thread talking to the server; the TUI watches them all through one shared event queue</i></p>

<div align="center">
	<h2>TALKATIVE USAGE</h2>
</div>

The recommended way to run the script is **uv<sup>4</sup>**, a fast Python tool manager: it creates the virtual environment<sup>5</sup> automatically and, since the project requires Python **≥ 3.14** (see [`script/pyproject.toml`](../script/pyproject.toml)), downloads a matching interpreter if the system one is older.

1. Install uv (only once):

```sh
curl -LsSf https://astral.sh/uv/install.sh | sh
```

> [!NOTE]
> The installer puts `uv` in `$HOME/.local/bin` and normally updates your `PATH` by itself. If `uv` is not found in a new shell, add it manually:
> ```sh
> export PATH="$PATH:$HOME/.local/bin"
> ```

2. Go to the Talkative directory:

```sh
cd ./script/talkative
```

3. Run the load test:

```sh
uv run ./main.py -n {NUMBER OF BOTS} --host {IRC SERVER ADDRESS} --port {PORT} -p {PASSWORD} -c {CHANNEL}
# e.g
uv run ./main.py -n 10 --host 127.0.0.1 --port 6667 -p "really_hard_password" -c "#loadtest"
```

> [!NOTE]
> A plain `python3` (≥ 3.14) works too, the script declaring zero dependencies. To do it by hand: `uv venv`, then `source .venv/bin/activate` (bash/zsh) or `source .venv/bin/activate.fish` (fish), then run `python ./main.py ...`.

<div align="center">
	<h2>TALKATIVE OPTIONS</h2>
</div>

| Flag | Long form | Default | Role |
| --- | --- | --- | --- |
| `-n` | `--clients` | `5` | Number of bots to spawn |
| `--host` | — | `127.0.0.1` | IRC server address |
| `--port` | — | `6667` | IRC server port |
| `-p` | `--password` | `pass` | Connection password sent with `PASS` |
| `-c` | `--channel` | `#room` | Channel every bot joins |

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- load test<sup>1</sup>: Hammering a server with simulated traffic to check it holds up under load.
- bot<sup>2</sup>: A fake IRC user: a small program that connects and chats like a real one would.
- TUI<sup>3</sup>: Terminal User Interface — a full-screen text interface drawn in the terminal, here with curses.
- uv<sup>4</sup>: A fast Python tool that creates environments and runs scripts, downloading the right interpreter when needed.
- virtual environment<sup>5</sup>: A private copy of Python for one project, so it does not depend on the system-wide installation.
