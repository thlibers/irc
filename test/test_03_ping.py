"""PING / PONG : le keep-alive du protocole."""

import unittest

from harness import IrcTestCase


class TestPing(IrcTestCase):

    def test_ping_pong(self):
        c = self.client("pinger")
        c.send("PING abc123")
        c.expect(r":ircserv PONG abc123\s*$")

    def test_ping_with_colon_token(self):
        """PING :token est une forme valide, le token revient aussi."""
        c = self.client("pinger")
        c.send("PING :tok42")
        c.expect(r":ircserv PONG tok42\r?$")

    def test_ping_no_argument(self):
        c = self.client("pinger")
        c.send("PING")
        c.expect_code(409)

    def test_ping_two_params_wrong_server(self):
        """PING a b : le second param doit etre le nom du serveur."""
        c = self.client("pinger")
        c.send("PING a b")
        c.expect_code(402)

    def test_ping_two_params_our_server(self):
        c = self.client("pinger")
        c.send("PING a ircserv")
        c.expect(r":ircserv PONG a\s*$")

    def test_ping_before_registration(self):
        """PING est autorise sur une connexion non enregistree."""
        c = self.client()
        c.send("PING hello")
        c.expect(r":ircserv PONG hello")


if __name__ == "__main__":
    unittest.main()
