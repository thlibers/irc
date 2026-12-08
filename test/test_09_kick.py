"""KICK : expulsion par un operateur, droits, cibles invalides."""

import unittest

from harness import IrcTestCase


class TestKick(IrcTestCase):

    def _chan_with_op_and_member(self):
        alice = self.client("alice")     # creatrice = operatrice
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        alice.drain()
        return alice, bob

    def test_operator_kicks_member(self):
        alice, bob = self._chan_with_op_and_member()
        alice.send("KICK #alpha bob :tres desole")
        bob.expect(r":alice![^\s]+ KICK #alpha bob :tres desole")
        # bob est bien sorti : la liste ne le montre plus
        alice.send("NAMES #alpha")
        line = alice.expect(r":ircserv 353 alice = #alpha :(.*)")
        self.assertNotIn("bob", line.split(":", 2)[2])

    def test_kick_default_reason_is_kicker_nick(self):
        alice, bob = self._chan_with_op_and_member()
        alice.send("KICK #alpha bob")
        bob.expect(r":alice![^\s]+ KICK #alpha bob :alice\s*$")

    def test_non_operator_cannot_kick(self):
        alice, bob = self._chan_with_op_and_member()
        bob.send("KICK #alpha alice :coup d'etat")
        bob.expect_code(482)

    def test_kick_target_not_on_channel(self):
        alice, _ = self._chan_with_op_and_member()
        self.client("carol")     # connectee, pas sur #alpha
        alice.send("KICK #alpha carol")
        alice.expect_code(441)

    def test_kick_unknown_channel(self):
        c = self.client("alice")
        c.send("KICK #void bob")
        c.expect_code(403)

    def test_kick_by_non_member(self):
        """Un utilisateur d'un autre canal ne peut pas kicker ici."""
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        outsider = self.client("zoe")
        outsider.join("#other")
        outsider.drain()
        outsider.send("KICK #alpha alice")
        outsider.expect_code(442)

    def test_kick_needs_two_parameters(self):
        c = self.client("alice")
        c.join("#alpha")
        c.drain()
        c.send("KICK #alpha")
        c.expect_code(461)
        c.send("KICK")
        c.expect_code(461)

    def test_kicked_user_can_rejoin(self):
        alice, bob = self._chan_with_op_and_member()
        alice.send("KICK #alpha bob :out")
        bob.drain()
        bob.send("JOIN #alpha")
        bob.expect(r":bob![^\s]+ JOIN #alpha")

    def test_last_kick_empties_channel(self):
        """Les kicks + part vident le canal, qui doit etre detruit."""
        alice, bob = self._chan_with_op_and_member()
        carol = self.client("carol")
        carol.join("#alpha")
        carol.drain()
        alice.send("KICK #alpha bob :bye")
        alice.send("KICK #alpha carol :bye")
        alice.send("PART #alpha")
        alice.drain()

        newcomer = self.client("dave")
        newcomer.join("#alpha")
        newcomer.expect(r":ircserv 353 dave = #alpha :@dave")


if __name__ == "__main__":
    unittest.main()
