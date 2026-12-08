"""PRIVMSG : messagerie canal et utilisateur, cibles multiples, erreurs."""

import unittest

from harness import IrcTestCase


class TestPrivmsg(IrcTestCase):

    def test_channel_message_reaches_other_members(self):
        alice = self.client("alice")
        alice.join("#room")
        alice.drain()
        bob = self.client("bob")
        bob.join("#room")
        bob.drain()
        alice.drain()

        alice.send("PRIVMSG #room :hello world")
        bob.expect(r":alice![^\s]+ PRIVMSG #room :hello world")

    def test_sender_does_not_receive_own_message(self):
        alice = self.client("alice")
        alice.join("#room")
        alice.drain()
        bob = self.client("bob")
        bob.join("#room")
        alice.drain()      # absorbe le JOIN de bob

        alice.send("PRIVMSG #room :echo me not")
        self.assert_no_reply(alice, message="le sender ne doit pas recevoir")

    def test_private_message_to_user(self):
        alice = self.client("alice")
        bob = self.client("bob")
        alice.send("PRIVMSG bob :psst, over here")
        bob.expect(r":alice![^\s]+ PRIVMSG bob :psst, over here")

    def test_channel_message_from_non_member(self):
        """Parler dans un canal ou on n'est pas -> 404 cannot send."""
        alice = self.client("alice")
        self.client("bob").join("#room")
        alice.send("PRIVMSG #room :let me in")
        alice.expect_code(404)

    def test_unknown_nick(self):
        alice = self.client("alice")
        alice.send("PRIVMSG ghost :anyone here?")
        alice.expect_code(401)

    def test_unknown_channel(self):
        alice = self.client("alice")
        alice.send("PRIVMSG #void :echo")
        alice.expect_code(403)

    def test_no_target(self):
        c = self.client("alice")
        c.send("PRIVMSG")
        c.expect_code(411)

    def test_no_text(self):
        c = self.client("alice")
        c.send("PRIVMSG #room")
        c.expect_code(412)

    def test_multiple_targets(self):
        """PRIVMSG #a,#b :texte : les deux canaux recoivent, une cible
        inconnue ne bloque pas les autres (RFC 1459 4.4.1)."""
        alice = self.client("alice")
        alice.send("JOIN #one,#two")     # membre des deux pour parler partout
        alice.drain()
        bob = self.client("bob")
        bob.send("JOIN #one,#two")
        bob.drain()
        alice.drain()

        alice.send("PRIVMSG #one,#two :salut les deux")
        bob.expect(r":alice![^\s]+ PRIVMSG #one :salut les deux")
        bob.expect(r":alice![^\s]+ PRIVMSG #two :salut les deux")

        alice.send("PRIVMSG #one,#void :mix")
        bob.expect(r":alice![^\s]+ PRIVMSG #one :mix")
        alice.expect_code(403)   # #void n'existe pas, mais #one a recu

    def test_private_and_channel_mixed_targets(self):
        alice = self.client("alice")
        alice.join("#one")
        alice.drain()
        bob = self.client("bob")
        bob.join("#one")
        alice.drain()
        bob.drain()

        alice.send("PRIVMSG #one,bob :mixed bag")
        bob.expect(r":alice![^\s]+ PRIVMSG #one :mixed bag")
        bob.expect(r":alice![^\s]+ PRIVMSG bob :mixed bag")
        self.assert_no_reply(alice, message="le sender ne recoit rien")

    def test_utf8_text(self):
        alice = self.client("alice")
        bob = self.client("bob")
        alice.send("PRIVMSG bob :héllo wörld ✓")
        bob.expect(r":alice![^\s]+ PRIVMSG bob :héllo wörld ✓")


if __name__ == "__main__":
    unittest.main()
