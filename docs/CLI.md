
<div align="center">
	<h1>CLI</h1>
</div>

This documentation explains the **Cli** class — the command line entry point of `ircserv`: how it validates the `<port>` and `<password>` typed by the user, how errors are reported, and how it hands control over to the `Server`.

A CLI (Command Line Interface) is a way of interacting with a program by typing text commands, instead of clicking buttons in a graphical interface (a GUI) or navigating a full-screen terminal interface (a TUI). Its advantage here: the whole configuration of the server fits in the process arguments (argv<sup>1</sup>) — a port and a password.

Everything the CLI does happens **before** any network activity: if the arguments are wrong, the program prints an error and exits with the failure exit code<sup>2</sup> **1** without ever opening a socket.

<div align="center">
	<h1>SUMMARY</h1>
</div>

- [USAGE](#usage)
- [PROGRAM FLOW](#program-flow)
- [THE CLI CLASS](#the-cli-class)
	- [THE CLI CLASS RUN](#the-cli-class-run)
	- [THE CLI CLASS HELP](#the-cli-class-help)
	- [THE CLI CLASS CLI_ERROR](#the-cli-class-cli-error)
- [GLOSSARY](#glossary)

<div align="center">
	<h1>USAGE</h1>
</div>

```sh
./ircserv <port> <password>
# e.g
./ircserv 6667 "really_hard_password"
```

| Argument | Type | Constraints |
| --- | --- | --- |
| `<port>` | `uint16_t` | Digits only, at most 5 characters, value between **1** and **65535** (port `0` is refused) |
| `<password>` | `std::string` | Up to **1024 characters**, trimmed of surrounding whitespace; this is the password clients must send with `PASS` |

Exactly two arguments are expected, plus the program name: fewer or more both throw a `Cli_error` (see [RUN](#the-cli-class-run)).

<div align="center">
	<h1>PROGRAM FLOW</h1>
</div>

```mermaid
flowchart TD
    main["main(argc, argv)"] --> ctor["Cli cli(argc, argv)"]
    ctor --> run["cli.run()"]
    run --> argc{"argc == 3 ?"}
    argc -- "no" --> cliErr["throw Cli_error"]
    argc -- "yes" --> checks["checkPort, then checkPassword"]
    checks -- "invalid" --> rtErr["throw std::runtime_error"]
    checks -- "valid" --> alloc["new (nothrow) Server(port, password)"]
    alloc -- "NULL" --> rtErr
    alloc -- "allocated" --> serve["_server->Run()"]
    serve --> success["return EXIT_SUCCESS"]
    cliErr --> catch1["Logging::error() << what, cli.help()"]
    rtErr --> catch2["Logging::error() << what"]
    catch1 --> failure["return EXIT_FAILURE"]
    catch2 --> failure
```
<p align="center"><i>Figure 1: from main() to the running server, and how every failure path exits with code 1</i></p>

The `Cli` class deliberately **does not** own the error printing: `run()` throws<sup>3</sup> and `main()` decides how to display the problem, through `Logging::error()` — the small colored logger declared in [`includes/Logging.hpp`](../includes/Logging.hpp). This keeps the CLI a pure *validator / launcher*.

The two catch blocks differ: a `Cli_error` is a usage mistake, so the help is printed with it; anything else (bad port, bad password, allocation failure) is reported without it.

<div align="center">
	<h1>THE CLI CLASS</h1>
</div>

Declared in [`includes/Cli.hpp`](../includes/Cli.hpp), implemented in [`sources/Cli.cpp`](../sources/Cli.cpp).

**Private members**

| Member | Type | Role |
| --- | --- | --- |
| `_server` | `Server *` | The server instance, `NULL` until `run()` allocates it |
| `_argc` | `int` | The argument count, as given by `main()` |
| `_argv` | `char **` | The argument array, as given by `main()` |

**Public members**

| Member | Role |
| --- | --- |
| `Cli(void)` | Default constructor, everything is `NULL`/`0` |
| `Cli(int &argc, char **&argv)` | Main constructor, stores the process arguments |
| `Cli(Cli &cpy)` | Copy constructor — **declared but never defined**: a `Cli` is not meant to be copied, and nothing ever calls it |
| `operator=(Cli &cpy)` | Assignment operator — declared but never defined, for the same reason |
| `~Cli(void)` | Destructor, `delete`s the `Server` it owns |
| `run()` | Validates the arguments, allocates the `Server` and runs it |
| `help()` | Prints the usage message |

> [!NOTE]
> The class holds a forward declaration<sup>4</sup> of `Server` (`class Server;`) instead of including the server header. This keeps `Cli.hpp` independent from the `Server` implementation.

<div align="center">
	<h2>THE CLI CLASS RUN</h2>
</div>

`run()` is the heart of the CLI. It performs, in order:

1. **Debug banner** — only when compiled with `make DEBUG=1`, logs a warning that debug mode is activated;
2. **Argument count check** — `argc < 3` throws `Cli_error(ENOE_ARGS)`, `argc > 3` throws `Cli_error(ETOM_ARGS)`;
3. **Port validation** — `helper::checkPort(argv[1])`: digits only, at most 5 characters, value in 1–65535, otherwise throws `std::runtime_error(EINVALID_PORT)`;
4. **Password validation** — `helper::checkPassword(argv[2])`: trims the surrounding whitespace and returns the password;
5. **Server launch** — `new (nothrow) Server(port, password)`, then `_server->Run()` takes over and blocks until the server stops; an allocation failure throws `std::runtime_error`.

If any step fails, `run()` throws and the error is handled by `main()`.

> [!WARNING]
> `checkPassword` is supposed to reject passwords longer than 1024 characters (`EPWD_TOO_LONG`), but the check **constructs the exception without ever throwing it**: today, any length is accepted. One missing `throw` in [`sources/namespace/helper/checkpassword.cpp`](../sources/namespace/helper/checkpassword.cpp).

<div align="center">
	<h2>THE CLI CLASS HELP</h2>
</div>

`help()` prints the usage on stderr<sup>5</sup>, using `argv[0]` as the program name. It is declared `throw()` — the C++98 way of promising it never throws — and is called by `main()` right after a `Cli_error` is caught, so the user always sees *why* it failed **and** *how* to fix it.

<div align="center">
	<h2>THE CLI CLASS CLI_ERROR</h2>
</div>

`Cli_error` is an exception<sup>3</sup> **nested inside the Cli class**. It inherits from `std::runtime_error` but keeps its own `_message`, so `what()` returns exactly the message given at construction:

| Member | Role |
| --- | --- |
| `Cli_error(void)` | Default constructor, message is `"undefined cli_error"` |
| `Cli_error(const std::string message)` | Builds the error with a custom message (usually a macro from [`irc.hpp`](../includes/irc.hpp), like `ENOE_ARGS`) |
| `~Cli_error(void)` | Destructor |
| `what()` | Returns the message as a C string |

The class is used for errors **the CLI itself detects** (wrong argument count). Errors detected by the `helper` functions are thrown as plain `std::runtime_error` and are caught by the generic `catch (std::exception &)` in `main()`.

<div align="center">
	<h1>GLOSSARY</h1>
</div>

- argv<sup>1</sup>: The array of strings a program receives at start: `argv[0]` is the program name, `argv[1]` and beyond the typed arguments.
- exit code<sup>2</sup>: The number a program returns to the shell: `0` means success, anything else (here `1`) signals a failure.
- exception<sup>3</sup>: A value "thrown" when something goes wrong, which unwinds the code until a matching `catch` takes it over.
- forward declaration<sup>4</sup>: Telling the compiler "this class exists" without showing its content, so a pointer to it can be held without including its header.
- stderr<sup>5</sup>: The error output stream, separate from the normal one, so program output and error messages do not mix.
