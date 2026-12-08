"""PART : sortie d'un canal, broadcast aux autres membres, erreurs."""

import unittest

from harness import IrcTestCase


class TestPart(IrcTestCase):

    def test_part_broadcast_and_membership_update(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        alice.drain()

        alice.send("PART #alpha")
        # alice et bob voient tous les deux la ligne de depart
        alice.expect(r":alice!alice@localhost PART #alpha\s*$")
        bob.expect(r":alice!alice@localhost PART #alpha\s*$")
        # la liste de bob ne montre plus alice (bob n'est pas operateur)
        bob.send("NAMES #alpha")
        bob.expect(r":ircserv 353 bob = #alpha :bob")

    def test_part_with_reason(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        alice.send("PART #alpha :gone to lunch")
        bob.expect(r":alice!alice@localhost PART #alpha :gone to lunch")

    def test_part_not_a_member(self):
        c = self.client("alice")
        self.client("bob").join("#alpha")
        c.send("PART #alpha")
        c.expect_code(442)

    def test_part_nonexistent_channel(self):
        c = self.client("alice")
        c.send("PART #nothere")
        c.expect_code(403)

    def test_part_no_parameter(self):
        c = self.client("alice")
        c.send("PART")
        c.expect_code(461)

    def test_part_multi_channels(self):
        c = self.client("alice")
        c.send("JOIN #one,#two")
        c.drain()
        c.send("PART #one,#two")
        c.expect(r":alice!alice@localhost PART #one")
        c.expect(r":alice!alice@localhost PART #two")

    def test_part_empty_channel_is_deleted(self):
        """Le canal disparait : le prochain arrivant redevient @ seul."""
        a = self.client("alice")
        a.join("#solo")
        a.send("PART #solo")
        a.drain()
        b = self.client("bob")
        b.join("#solo")
        b.expect(r":ircserv 353 bob = #solo :@bob")

    def test_part_one_of_two_channels(self):
        """PART d'un canal ne doit pas affecter l'autre."""
        c = self.client("alice")
        c.send("JOIN #one,#two")
        c.drain()
        c.send("PART #one")
        c.drain()
        c.send("NAMES #two")
        c.expect(r":ircserv 353 alice = #two :@alice")


if __name__ == "__main__":
    unittest.main()
