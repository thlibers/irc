"""Validation des arguments de la ligne de commande (sans serveur)."""

import subprocess
import unittest

from harness import IRCSERV, REPO_ROOT


def run_cli(*args):
    """Lance ./ircserv avec les arguments donnes et attend sa fin."""
    return subprocess.run(
        [IRCSERV, *args], cwd=REPO_ROOT,
        capture_output=True, text=True, timeout=10)


class TestCli(unittest.TestCase):

    def test_no_arguments(self):
        proc = run_cli()
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Not enought arguments", proc.stderr)
        self.assertIn("Usage:", proc.stderr)

    def test_only_port(self):
        proc = run_cli("6667")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Not enought arguments", proc.stderr)

    def test_too_many_arguments(self):
        proc = run_cli("6667", "pw", "extra")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Too many arguments", proc.stderr)
        self.assertIn("Usage:", proc.stderr)

    def test_port_zero(self):
        proc = run_cli("0", "pw")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Invalid port number", proc.stderr)

    def test_port_too_high(self):
        proc = run_cli("99999", "pw")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Invalid port number", proc.stderr)

    def test_port_not_a_number(self):
        proc = run_cli("abc", "pw")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Invalid port number", proc.stderr)

    def test_port_negative(self):
        proc = run_cli("-1", "pw")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Invalid port number", proc.stderr)

    def test_port_sixty_five_thousand(self):
        """65535 est le dernier port valide : le serveur doit partir."""
        proc = subprocess.Popen(
            [IRCSERV, "65535", "pw"], cwd=REPO_ROOT,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            # encore vivant apres une seconde == il a demarre et ecoute
            time.sleep(1)
            self.assertIsNone(proc.poll())
        finally:
            proc.kill()
            proc.wait()

    def test_second_server_on_taken_port_dies(self):
        """Un deuxieme serveur sur un port pris doit mourir, pas rester."""
        from harness import ServerFixture
        server = ServerFixture().start()
        try:
            proc = subprocess.Popen(
                [IRCSERV, str(server.port), "pw"], cwd=REPO_ROOT,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            output = proc.communicate(timeout=5)[0]
            self.assertNotEqual(proc.returncode, 0)
            self.assertIn("bind() failed", output)
        finally:
            server.stop()


import time  # noqa: E402  (utilise dans test_port_sixty_five_thousand)

if __name__ == "__main__":
    unittest.main()
