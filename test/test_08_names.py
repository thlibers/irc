"""NAMES : liste des membres d'un canal, canal inconnu, liste globale."""

import unittest

from harness import IrcTestCase


class TestNames(IrcTestCase):

    def test_names_lists_every_member(self):
        self.client("alice").join("#alpha")
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        bob.send("NAMES #alpha")
        line = bob.expect(r":ircserv 353 bob = #alpha :(.*)")
        members = line.split(":", 2)[2].split()
        self.assertIn("@alice", members)
        self.assertIn("bob", members)
        bob.expect_code(366)

    def test_names_unknown_channel(self):
        c = self.client("alice")
        c.send("NAMES #void")
        c.expect_code(403)
        c.expect_code(366)

    def test_names_without_parameter_lists_all(self):
        """NAMES seul liste tous les canaux visibles."""
        self.client("alice").join("#one")
        bob = self.client("bob")
        bob.join("#two")
        bob.drain()

        bob.send("NAMES")
        lines = bob.drain(0.8)
        joined = "\n".join(lines)
        self.assertIn("#one", joined)
        self.assertIn("#two", joined)
        self.assertIn("366", joined)

    def test_names_shows_operator_prefix(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        alice.send("NAMES #alpha")
        line = alice.expect(r":ircserv 353 alice = #alpha :(.*)")
        self.assertIn("@alice", line.split(":", 2)[2])

    def test_names_after_kick_or_part(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        bob.send("PART #alpha")
        bob.drain()
        alice.send("NAMES #alpha")
        line = alice.expect(r":ircserv 353 alice = #alpha :(.*)")
        self.assertNotIn("bob", line.split(":", 2)[2])


if __name__ == "__main__":
    unittest.main()
