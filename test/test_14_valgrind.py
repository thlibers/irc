"""Test memoire : un scenario complet sous valgrind (le sujet interdit
les fuites). Le serveur est arrete par SIGINT pour passer par le
destructeur ~Server, ce qui valide aussi le nettoyage des clients et des
canaux."""

import os
import shutil
import signal
import socket
import subprocess
import time
import unittest

from harness import IRCSERV, REPO_ROOT, free_port, IrcClient

VALGRIND = shutil.which("valgrind")
LOG = "/tmp/opencode/valgrind_ircserv.log"


@unittest.skipIf(VALGRIND is None, "valgrind n'est pas installe")
class TestValgrind(unittest.TestCase):

    def test_full_scenario_no_leaks(self):
        port = free_port()
        password = "testpass"
        if os.path.exists(LOG):
            os.unlink(LOG)
        proc = subprocess.Popen(
            [VALGRIND, "--error-exitcode=97", "--log-file=" + LOG,
             IRCSERV, str(port), password],
            cwd=REPO_ROOT, stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL)
        try:
            # attend que le serveur (ralenti par valgrind) ecoute
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                self.assertIsNone(proc.poll(),
                                   "le serveur est mort sous valgrind")
                try:
                    socket.create_connection(("127.0.0.1", port),
                                              timeout=0.5).close()
                    break
                except OSError:
                    time.sleep(0.2)
            else:
                self.fail("le serveur n'ecoute pas (30s sous valgrind)")

            # scenario complet : registration, canal, modes, discussion,
            # kick, part, quit — pour couvrir un max de chemins memoire
            alice = IrcClient(port, password)
            alice.register("alice")
            alice.join("#memory")
            bob = IrcClient(port, password)
            bob.register("bob")
            bob.join("#memory")
            alice.drain(0.3)
            bob.drain(0.3)

            alice.send("MODE #memory +t")
            alice.send("TOPIC #memory :le topic du test")
            alice.send("PRIVMSG #memory :bonjour bob")
            alice.send("MODE #memory +o bob")
            bob.send("PRIVMSG alice :message prive")
            alice.send("KICK #memory bob :assez discute")
            bob.send("JOIN #memory")            # bob revient...
            bob.send("PRIVMSG alice :dernier message")
            alice.drain(0.5)                    # ...donc son QUIT sera diffuse
            bob.send("QUIT :bye bob")
            alice.expect(r"QUIT :bye bob")
            bob.wait_eof(timeout=10)     # c'est bob dont le serveur ferme la socket

            # un client non enregistre qui deco (chemin du broadcast vide)
            ghost = IrcClient(port, password)
            ghost.close()
            alice.close()
            bob.close()

            # un client non enregistre qui deco (chemin du broadcast vide)
            ghost = IrcClient(port, password)
            ghost.close()

            # arret propre : SIGINT -> Run() sort -> ~Server libere tout
            proc.send_signal(signal.SIGINT)
            rc = proc.wait(timeout=60)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()

        if rc == 97:
            with open(LOG) as f:
                summary = f.read()
            leaks = [l for l in summary.splitlines()
                     if "definitely lost" in l or "ERROR SUMMARY" in l
                     or "Invalid" in l or "LEAK SUMMARY" in l]
            self.fail(
                "valgrind a trouve des erreurs/fuites :\n  "
                + "\n  ".join(leaks[:20]))
        self.assertEqual(rc, 0, "le serveur a quitte avec une erreur")
        # verifie aussi le resume dans le log (exit 0 et fuites quand meme)
        with open(LOG) as f:
            log = f.read()
        for bad in ("definitely lost bytes", "indirectly lost bytes"):
            for line in log.splitlines():
                if bad in line and "0 bytes" not in line:
                    self.fail("fuite detectee : %s" % line.strip())


if __name__ == "__main__":
    unittest.main()
