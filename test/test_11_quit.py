"""QUIT : broadcast du depart aux canaux, avec et sans raison."""

import unittest

from harness import IrcTestCase


class TestQuit(IrcTestCase):

    def test_quit_with_reason_broadcast_to_channel(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.send("QUIT :gone fishing")
        bob.expect(r":alice!alice@localhost QUIT :gone fishing")
        alice.wait_eof()

    def test_quit_without_reason_defaults(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.send("QUIT")
        bob.expect(r":alice!alice@localhost QUIT :Client quit\s*$")

    def test_dropped_connection_broadcasts_quit(self):
        """Fermeture sauvage du socket : les canaux sont prevenus quand
        meme, avec la raison par defaut."""
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.close()
        bob.expect(r":alice!alice@localhost QUIT :Client quit\s*$")

    def test_quit_reaches_every_shared_channel(self):
        """Un membre present sur deux canaux avec le meme temoin recoit
        un QUIT par canal partage (et pas pour les autres)."""
        alice = self.client("alice")
        alice.send("JOIN #one,#two")
        alice.drain()
        bob = self.client("bob")
        bob.send("JOIN #one,#two")
        bob.drain()
        carol = self.client("carol")
        carol.join("#other")
        carol.drain()

        alice.send("QUIT :adios")
        quit_lines = [l for l in bob.drain(1.0) if "QUIT" in l]
        self.assertEqual(len(quit_lines), 2,
                         "bob doit voir un QUIT par canal partage : %s" % quit_lines)
        # carol n'a rien partage avec alice : rien recu
        self.assert_no_reply(carol, message="carol ne partage aucun canal")

    def test_unregistered_disconnect_is_silent(self):
        """Un client non enregistre qui deco ne declenche aucun broadcast."""
        ghost = self.client()
        ghost.send("NICK never_registered")
        witness = self.client("bob")
        witness.join("#alpha")
        witness.drain()
        ghost.close()
        self.assert_no_reply(witness, message="rien a broadcaster")

    def test_last_member_quit_deletes_channel(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        alice.send("QUIT :last one out")
        alice.wait_eof()

        bob = self.client("bob")
        bob.join("#alpha")
        bob.expect(r":ircserv 353 bob = #alpha :@bob")

    def test_quit_reason_with_spaces(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        alice.send("QUIT :je vais manger une pizza")
        bob.expect(r":alice!alice@localhost QUIT :je vais manger une pizza")

    def test_plain_quit_argument_as_reason(self):
        """QUIT raison (sans les deux points) doit aussi marcher."""
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        alice.send("QUIT brb")
        bob.expect(r":alice!alice@localhost QUIT :brb\s*$")


if __name__ == "__main__":
    unittest.main()
