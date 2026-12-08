"""MODE : requete 324, modes i/t/k/l/o, droits d'operateur, erreurs."""

import unittest

from harness import IrcTestCase


class TestMode(IrcTestCase):

    def _op(self, nick="alice", channel="#alpha"):
        c = self.client(nick)
        c.join(channel)
        c.drain()
        return c

    def test_mode_query_returns_324(self):
        c = self._op()
        c.send("MODE #alpha")
        c.expect(r":ircserv 324 alice #alpha \+")

    def test_mode_query_on_unknown_channel(self):
        c = self.client("alice")
        c.send("MODE #void")
        c.expect_code(403)

    def test_mode_not_channel_name(self):
        c = self.client("alice")
        c.send("MODE notachan")
        c.expect_code(403)

    def test_mode_no_parameter(self):
        c = self.client("alice")
        c.send("MODE")
        c.expect_code(461)

    def test_mode_ban_list_ends_immediately(self):
        """MODE #chan b : aucune ban, le serveur ferme par 368."""
        c = self._op()
        c.send("MODE #alpha b")
        c.expect_code(368)

    def test_invite_only_mode(self):
        c = self._op()
        c.send("MODE #alpha +i")
        c.expect(r":alice!alice@localhost MODE #alpha \+i")

        # un non invite ne peut plus entrer
        outsider = self.client("mallory")
        outsider.send("JOIN #alpha")
        outsider.expect_code(473)

        # retrait du mode, maintenant il peut
        c.send("MODE #alpha -i")
        c.expect(r":alice!alice@localhost MODE #alpha -i")
        outsider.send("JOIN #alpha")
        outsider.expect(r":mallory![^\s]+ JOIN #alpha")

    def test_topic_lock_broadcast(self):
        c = self._op()
        c.send("MODE #alpha +t")
        c.expect(r":alice!alice@localhost MODE #alpha \+t")
        c.send("MODE #alpha")
        c.expect(r":ircserv 324 alice #alpha \+t")

    def test_key_mode_join_requires_key(self):
        c = self._op()
        c.send("MODE #alpha +k s3cret")
        c.expect(r":alice!alice@localhost MODE #alpha \+k s3cret")

        outsider = self.client("mallory")
        outsider.send("JOIN #alpha")
        outsider.expect_code(475)
        outsider.send("JOIN #alpha s3cret")
        outsider.expect(r":mallory![^\s]+ JOIN #alpha")

    def test_key_shown_to_members_hidden_to_others(self):
        """324 montre la cle aux membres, '*' aux autres."""
        c = self._op()
        c.send("MODE #alpha +k hunter2")
        c.drain()
        c.send("MODE #alpha")
        self.assertIn("hunter2", c.expect_code(324))

        outsider = self.client("mallory")
        outsider.send("MODE #alpha")
        line = outsider.expect_code(324)
        self.assertNotIn("hunter2", line)

    def test_remove_key(self):
        c = self._op()
        c.send("MODE #alpha +k pw123")
        c.drain()
        c.send("MODE #alpha -k")
        c.expect(r":alice!alice@localhost MODE #alpha -k")

        outsider = self.client("mallory")
        outsider.send("JOIN #alpha")
        outsider.expect(r":mallory![^\s]+ JOIN #alpha")

    def test_limit_mode_blocks_extra_members(self):
        c = self._op()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        c.drain()
        c.send("MODE #alpha +l 2")
        c.expect(r":alice!alice@localhost MODE #alpha \+l 2")

        carol = self.client("carol")
        carol.send("JOIN #alpha")
        carol.expect_code(471)

    def test_limit_removed_lets_back_in(self):
        c = self._op()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        c.drain()
        c.send("MODE #alpha +l 2")
        c.drain()
        carol = self.client("carol")
        carol.send("JOIN #alpha")
        carol.expect_code(471)

        c.send("MODE #alpha -l")
        c.expect(r":alice!alice@localhost MODE #alpha -l")
        carol.send("JOIN #alpha")
        carol.expect(r":carol![^\s]+ JOIN #alpha")

    def test_limit_invalid_value(self):
        c = self._op()
        c.send("MODE #alpha +l zero")
        c.expect_code(696)      # invalid mode parameter

    def test_operator_promotion_and_demotion(self):
        alice = self._op()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.send("MODE #alpha +o bob")
        alice.expect(r":alice!alice@localhost MODE #alpha \+o bob")

        # bob est operateur : il peut kicker alice
        bob.send("KICK #alpha alice :role reversal")
        bob.expect(r":bob![^\s]+ KICK #alpha alice :role reversal")

        # alice n'est plus sur le canal : ce n'est meme plus une question
        # de cible introuvable, la modification est refusee avant (482)
        alice.send("MODE #alpha -o alice")
        alice.expect_code(482)

    def test_mode_change_requires_operator(self):
        alice = self._op()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        bob.send("MODE #alpha +i")
        bob.expect_code(482)

    def test_mode_o_requires_argument(self):
        c = self._op()
        c.send("MODE #alpha +o")
        c.expect_code(461)

    def test_mode_o_unknown_target(self):
        c = self._op()
        c.send("MODE #alpha +o ghost")
        c.expect_code(441)

    def test_unknown_mode_letter(self):
        c = self._op()
        c.send("MODE #alpha +Z")
        c.expect_code(472)

    def test_combined_modes_one_line(self):
        c = self._op()
        c.send("MODE #alpha +it")
        c.expect(r":alice!alice@localhost MODE #alpha \+it")
        c.send("MODE #alpha -it")
        c.expect(r":alice!alice@localhost MODE #alpha -it")

    def test_noop_mode_change_not_broadcast(self):
        """Remettre un mode deja actif ne doit rien broadcaster."""
        c = self._op()
        c.send("MODE #alpha +i")
        c.drain()
        c.send("MODE #alpha +i")
        self.assert_no_reply(c, message="mode deja actif")


if __name__ == "__main__":
    unittest.main()
