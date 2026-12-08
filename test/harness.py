"""
harness.py — boite a outils pour la suite de tests de ircserv.

Fournit :
  - IrcClient   : un mini client IRC (connect, send, expect, drain...)
  - ServerFixture : lance un ./ircserv sur un port libre, verifie qu'il
                   ecoute vraiment, et l'arrete proprement
  - IrcTestCase : classe de base unittest avec un serveur partage par
                  classe de tests et des clients nettoyes a chaque test

Points importants :
  - le port est choisi libre (bind(0)) et le process est verifie vivant :
    si un ancien ircserv squatte le port le test echoue immediatement avec
    un message clair au lieu de tester le mauvais binaire
  - les lignes sont lues par periode de calme (quiet window) : on lit tant
    que des donnees arrivent, plus `timeout` de silence
"""

import os
import re
import select
import signal
import socket
import subprocess
import time
import unittest

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IRCSERV = os.path.join(REPO_ROOT, "ircserv")
SERVER_NAME = "ircserv"          # doit suivre SERVER_NAME de irc.hpp
DEFAULT_PASSWORD = "testpass"


def free_port():
    """Reserve un port TCP libre puis le rend (fenetre de course minuscule,
    mais aucun autre ircserv ne doit tourner pendant la suite)."""
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class IrcClient:
    """Mini client IRC non bloquant pour piloter le serveur dans les tests."""

    def __init__(self, port, password=DEFAULT_PASSWORD, nick=None, user=None):
        self.port = port
        self.password = password
        self.inbox = []          # lignes recues non encore consommees
        self.buffer = b""        # donnees partielles sans \\n
        self.eof = False
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.sock.setblocking(False)
        if nick is not None:
            self.register(nick, user)

    # --- emission -----------------------------------------------------------

    def send(self, line):
        """Envoie une ligne IRC, ajoute le CRLF manquant."""
        if not line.endswith("\r\n"):
            line += "\r\n"
        self.sock.sendall(line.encode("utf-8"))

    def send_raw(self, data):
        """Envoie des octets bruts (tests de fragmentation / robustesse)."""
        self.sock.sendall(data)

    # --- reception ----------------------------------------------------------

    def _pump(self, timeout):
        """Lit le socket pendant `timeout` secondes de silence consecutif.
        Retourne les lignes completes receuillies (elles restent aussi
        dans self.inbox)."""
        fresh = []
        deadline = time.monotonic() + timeout
        while not self.eof:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                break
            ready, _, _ = select.select([self.sock], [], [], remaining)
            if not ready:
                break
            try:
                data = self.sock.recv(4096)
            except (BlockingIOError, InterruptedError):
                continue
            if not data:
                self.eof = True
                break
            self.buffer += data
            # des donnees sont arrivees : la fenetre de calme repart
            deadline = time.monotonic() + timeout
        while b"\n" in self.buffer:
            raw, self.buffer = self.buffer.split(b"\n", 1)
            line = raw.rstrip(b"\r").decode("utf-8", "replace")
            self.inbox.append(line)
            fresh.append(line)
        return fresh

    def expect(self, pattern, timeout=2.0, desc=None):
        """Attend une ligne correspondant a la regex `pattern`.
        Consomme l'inbox jusqu'a la ligne trouvee incluse. Retourne la
        ligne. Echoue avec le contenu de l'inbox dans le message."""
        rx = re.compile(pattern)
        # 1. cherche dans ce qui est deja arrive
        for index, line in enumerate(self.inbox):
            if rx.search(line):
                self.inbox = self.inbox[index + 1:]
                return line
        # 2. sinon lit le socket jusqu'au timeout
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and not self.eof:
            self._pump(0.2)
            for index, line in enumerate(self.inbox):
                if rx.search(line):
                    self.inbox = self.inbox[index + 1:]
                    return line
        shown = "\n".join("  | " + l for l in self.inbox[-12:]) or "  (rien recu)"
        raise AssertionError(
            "Aucune ligne ne matche %r%s\nRecu :\n%s"
            % (pattern, " (%s)" % desc if desc else "", shown))

    def expect_code(self, code, timeout=2.0, desc=None):
        """Attend un numeric IRC du serveur, ex: expect_code(433)."""
        return self.expect(rf":{SERVER_NAME} {code:03d}\b", timeout,
                          desc or "numeric %03d" % code)

    def drain(self, timeout=0.4):
        """Lit jusqu'au calme et retourne TOUTES les lignes pendantes
        (inbox + nouvelles). L'inbox finit vide."""
        self._pump(timeout)
        lines, self.inbox = self.inbox, []
        return lines

    def wait_eof(self, timeout=3.0):
        """Attend que le serveur ferme la connexion."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and not self.eof:
            self._pump(0.2)
        if not self.eof:
            raise AssertionError("Le serveur n'a pas ferme la connexion")

    # --- scenarios ----------------------------------------------------------

    def register(self, nick, user=None, wait=True):
        """Enregistrement classique PASS/NICK/USER puis attend le burst.
        Retourne toutes les lignes du burst de bienvenue."""
        user = user if user is not None else nick.lower()
        self.send("PASS " + self.password)
        self.send("NICK " + nick)
        self.send("USER %s 0 * :%s" % (user, user))
        if not wait:
            return []
        self.expect_code(1, desc="001 pour " + nick)
        rest = self.drain()
        return [":%s 001" % SERVER_NAME] + rest

    def join(self, channel, timeout=2.0):
        self.send("JOIN " + channel)
        self.expect(rf"JOIN {re.escape(channel)}\s*$", timeout,
                    desc="JOIN " + channel)

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


class ServerFixture:
    """Un processus ./ircserv vivant le temps d'une classe de tests."""

    def __init__(self, password=DEFAULT_PASSWORD, port=None, logfile=None):
        self.port = port if port is not None else free_port()
        self.password = password
        self.proc = None
        self.logfile = logfile

    def start(self, binary=IRCSERV, extra_args=()):
        if not os.path.exists(binary):
            raise AssertionError("%s introuvable : lance `make` a la racine" % binary)
        args = [binary, str(self.port), self.password, *extra_args]
        out = open(self.logfile, "ab") if self.logfile else subprocess.DEVNULL
        self.proc = subprocess.Popen(
            args, cwd=REPO_ROOT, stdout=out, stderr=subprocess.STDOUT)
        # attend que le port accepte des connexions, et verifie que le
        # process est vivant : s'il meurt (bind() failed sur un port pris)
        # on refuse de tester contre un eventuel vieux serveur
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise AssertionError(
                    "ircserv est mort au lancement (port %d deja pris ?)\n"
                    "stdout/stderr : %s" % (self.port, self.tail()))
            try:
                probe = socket.create_connection(("127.0.0.1", self.port), timeout=0.3)
                probe.close()
                return self
            except OSError:
                time.sleep(0.05)
        raise AssertionError("ircserv n'ecoute pas sur le port %d" % self.port)

    def tail(self):
        if self.logfile and os.path.exists(self.logfile):
            with open(self.logfile, "rb") as f:
                return f.read()[-2000:].decode("utf-8", "replace")
        return "(pas de log)"

    def stop(self, sig=signal.SIGINT):
        if self.proc is None:
            return
        if self.proc.poll() is None:
            self.proc.send_signal(sig)
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5)
        self.proc = None


class IrcTestCase(unittest.TestCase):
    """Classe de base : un serveur par classe de tests, nettoye a chaque
    test (les clients sont fermes dans tearDown)."""

    password = DEFAULT_PASSWORD

    @classmethod
    def setUpClass(cls):
        logfile = os.environ.get("IRC_TEST_LOG")
        cls.server = ServerFixture(
            password=cls.password,
            logfile=(logfile + ".%s.log" % cls.__name__) if logfile else None
        ).start()

    @classmethod
    def tearDownClass(cls):
        cls.server.stop()

    def setUp(self):
        self._clients = []

    def tearDown(self):
        for client in self._clients:
            client.close()

    def client(self, nick=None):
        """Cree un client. Si nick est donne il est enregistre d'office."""
        c = IrcClient(self.server.port, self.server.password, nick=nick)
        self._clients.append(c)
        return c

    def assert_no_reply(self, client, timeout=0.6, message=""):
        """Assert qu'aucune ligne n'arrive dans la fenetre de temps."""
        lines = client.drain(timeout)
        if lines:
            raise AssertionError(
                "Reponse inattendue%s : %s" % (message, lines))
