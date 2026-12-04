## @file __init__.py
#  @brief Package entry point for the ft_irc load-test tool.
#
#  Parses the command-line arguments, spawns the simulated clients and
#  runs the terminal user interface.

import argparse
import queue
import threading

from .client import Client
from .tui import TUI


## @brief Program entry point: parse CLI arguments and run the load test.
#
#  Creates the shared event queue and stop event, spawns one Client thread
#  per requested client, runs the TUI, then stops and joins every thread.
#
#  @param argv  Optional list of command-line arguments; defaults to
#               sys.argv when None.
#  @return None
def main(argv=None) -> None:
	parser = argparse.ArgumentParser(description="ft_irc load test client")
	parser.add_argument("-n", "--clients", type=int, default=5,
						help="number of simulated clients to spawn")
	parser.add_argument("--host", default="127.0.0.1",
						help="IRC server host")
	parser.add_argument("--port", type=int, default=6667,
						help="IRC server port")
	parser.add_argument("-p", "--password", default="pass",
						help="connection password (PASS)")
	parser.add_argument("-c", "--channel", default="#room",
						help="channel every client joins")
	args = parser.parse_args(argv)

	events = queue.Queue()
	stop = threading.Event()

	clients = [
		Client(i, args.host, args.port, args.password, args.channel, events, stop)
		for i in range(args.clients)
	]

	for client in clients:
		client.start()

	try:
		TUI(clients, events, stop).run()
	finally:
		stop.set()
		for client in clients:
			client.join(timeout=1.0)
