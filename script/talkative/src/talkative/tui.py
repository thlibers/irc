## @file tui.py
#  @brief Terminal user interface for the ft_irc load-test tool.
#
#  Displays the live state of every simulated client with curses and
#  falls back to a plain streaming view when no TTY is available.

import curses
import queue
import time

from src.talkative.client import Client


## @brief The TUI class, using a small tty.
#
#  Monitors every Client thread through the shared event queue and
#  renders their status (nick, connection flag, counters, last event)
#  once per frame.
class TUI:
	## @brief Constructor of the TUI.
	#
	#  @param clients     The list with every client to monitor.
	#  @param events      queue.Queue fed by the clients.
	#  @param stop_event  threading.Event used to stop clients and the UI.
	#  @return None
	def __init__(self, clients : list[Client], events, stop_event):
		self._clients = clients
		self._events = events
		self._stop = stop_event
		self._last = {}

	## @brief Start the interface.
	#
	#  Runs the curses main loop; if the terminal is not usable
	#  (piped output, weird TERM...), falls back to a plain streaming
	#  view so the tool still works.
	#
	#  @return None
	def run(self):
		try:
			curses.wrapper(self._loop)
		except curses.error:
			# Not a TTY (piped output, weird TERM...): fall back to a plain
			# streaming view so the tool still works.
			self._fallback()

	## @brief Curses main loop: drain events, redraw, wait for 'q' input to leave the program.
	#
	#  Called by curses.wrapper(); sets the shared stop event on exit so
	#  every client thread shuts down as well.
	#
	#  @param stdscr  Main curses window provided by curses.wrapper().
	#  @return None
	def _loop(self, stdscr):
		curses.curs_set(0)
		stdscr.nodelay(True)
		curses.use_default_colors()
		curses.init_pair(1, curses.COLOR_GREEN, -1)
		curses.init_pair(2, curses.COLOR_RED, -1)
		curses.init_pair(3, curses.COLOR_CYAN, -1)
		curses.init_pair(4, curses.COLOR_YELLOW, -1)

		while not self._stop.is_set():
			self._drain()
			self._draw(stdscr)

			key = stdscr.getch()
			if key in (ord("q"), ord("Q")):
				break
			time.sleep(0.05)

		self._stop.set()

	## @brief Move every pending event from the shared queue into _last.
	#
	#  Keeps only the most recent event per client id.
	#
	#  @return None
	def _drain(self):
		while True:
			try:
				event = self._events.get_nowait()
			except queue.Empty:
				break
			cid, nick, direction, text = event
			self._last[cid] = (direction, text)

	## @brief Redraw one frame: header, one status row per client, footer.
	#
	#  Rows are truncated to the terminal width and colored by event
	#  direction (yellow ">>", cyan "<<", red "!!").
	#
	#  @param stdscr  Main curses window to draw into.
	#  @return None
	def _draw(self, stdscr):
		stdscr.erase()
		height, width = stdscr.getmaxyx()
		if width < 20 or height < 3:
			stdscr.addstr(0, 0, "terminal too small")
			stdscr.refresh()
			return

		header = f" ft_irc load test - {len(self._clients)} clients - [q] quit "
		stdscr.addnstr(0, 0, header, width - 1, curses.A_BOLD)

		row = 2
		for client in self._clients:
			if row >= height - 1:
				break
			cid, nick, connected, sent, recv, last = client.status()

			# Left column: id + nick
			stdscr.addnstr(row, 0, f" {nick:<12}", width - 1)

			# Status flag, colored
			if connected:
				stdscr.addnstr(row, 14, " connected ", width - 15, curses.color_pair(1))
			else:
				stdscr.addnstr(row, 14, "  OFFLINE  ", width - 15, curses.color_pair(2))

			# Counters
			stdscr.addnstr(row, 26, f" sent={sent:<4} recv={recv:<4}", width - 27)

			# Last event, truncated to fit
			direction, text = self._last.get(cid, ("--", "starting..."))
			line = f" {direction} {text}"
			color = 0
			if direction == ">>":
				color = curses.color_pair(4)
			elif direction == "<<":
				color = curses.color_pair(3)
			elif direction == "!!":
				color = curses.color_pair(2)
			stdscr.addnstr(row, 48, line, max(0, width - 49), color)

			row += 1

		stdscr.addnstr(height - 1, 0, " [q] quit ", width - 1, curses.A_REVERSE)
		stdscr.refresh()

	## @brief Plain streaming fallback used when curses is unavailable.
	#
	#  Prints every event as it arrives until Ctrl+C is pressed, then
	#  sets the shared stop event so the client threads terminate.
	#
	#  @return None
	def _fallback(self):
		print("Running without a TTY (streaming events, Ctrl+C to stop).")
		try:
			while not self._stop.is_set():
				try:
					cid, nick, direction, text = self._events.get(timeout=0.2)
					print(f"{nick:<12} {direction} {text}")
				except queue.Empty:
					continue
		except KeyboardInterrupt:
			pass
		finally:
			self._stop.set()
