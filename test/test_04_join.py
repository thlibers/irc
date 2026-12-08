"""JOIN : creation de canal, broadcast, listes multi-canaux, erreurs."""

import re
import unittest

from harness import IrcTestCase


class TestJoin(IrcTestCase):

    def test_join_creates_channel(self):
        c = self.client("alice")
        c.join("#alpha")
        # le createur est @ dans le NAMES, et la liste se termine par 366
        c.expect(r":ircserv 353 alice = #alpha :@alice")
        c.expect(r":ircserv 366 alice #alpha :End of /NAMES list")

    def test_join_broadcast_to_existing_members(self):
        """Le deuxieme membre voit le JOIN arrive du premier et vice versa."""
        first = self.client("alice")
        first.join("#alpha")
        first.drain()

        second = self.client("bob")
        second.join("#alpha")
        # bob voit alice dans le NAMES
        second.expect(r":ircserv 353 bob = #alpha :@alice")
        # alice voit bob arriver
        first.expect(r":bob![^\s]+ JOIN #alpha\s*$")

    def test_join_same_channel_twice(self):
        """Rejoindre un canal ou on est deja ne fait rien (pas de 353)."""
        c = self.client("alice")
        c.join("#alpha")
        c.drain()
        c.send("JOIN #alpha")
        self.assert_no_reply(c, message="apres un second JOIN")

    def test_join_multi_channels(self):
        """JOIN #a,#b : les deux canaux doivent etre rejoins (regression
        du bug de decoupage des virgules dans Message)."""
        c = self.client("alice")
        c.send("JOIN #one,#two")
        c.expect(r":alice!alice@localhost JOIN #one")
        c.expect(r":alice!alice@localhost JOIN #two")

    def test_join_multi_channels_with_keys(self):
        """JOIN #a,#b k1 : une seule cle pour deux canaux ne doit rien casser."""
        c = self.client("alice")
        c.send("JOIN #one,#two key1")
        c.expect(r":alice!alice@localhost JOIN #one")
        c.expect(r":alice!alice@localhost JOIN #two")

    def test_join_invalid_name(self):
        c = self.client("alice")
        c.send("JOIN nothash")
        c.expect_code(403)
        c.send("JOIN #bad,name")
        c.expect_code(403)

    def test_join_empty_parameter(self):
        c = self.client("alice")
        c.send("JOIN")
        c.expect_code(461)

    def test_join_before_registration(self):
        c = self.client()
        c.send("JOIN #alpha")
        c.expect_code(451)

    def test_channel_deleted_when_empty(self):
        """Un canal vide est detruit : le prochain joiner repart de zero
        (pas de membre fantome)."""
        a = self.client("alice")
        a.join("#ghost")
        a.drain()
        a.send("PART #ghost")
        a.drain()
        a.close()

        b = self.client("bob")
        b.join("#ghost")
        # bob doit etre seul, et operateur (canal recree)
        b.expect(r":ircserv 353 bob = #ghost :@bob")

    def test_case_insensitive_channel_lookup(self):
        """#Alpha, #alpha et #ALPHA designent le meme canal (la cle map est
        lowercased, tous les lookups aussi)."""
        a = self.client("alice")
        a.join("#Alpha")
        a.drain()

        b = self.client("bob")
        b.send("JOIN #ALPHA")                 # majuscule
        b.expect(r":ircserv 353 bob = #Alpha :@alice")

        c = self.client("carol")
        c.send("JOIN #alpha")                 # minuscule
        c.expect(r":ircserv 353 carol = #Alpha :@alice bob")

        # et PART marche avec n'importe quelle casse
        b.send("PART #AlPhA :bye")
        b.expect(r":bob!bob@localhost PART #Alpha :bye")
        a.expect(r":bob!bob@localhost PART #Alpha :bye")

    def test_ampersand_channel(self):
        """&chan est un nom de canal valide (CHANTYPES=#&)."""
        c = self.client("alice")
        c.send("JOIN &local")
        c.expect(r":alice!alice@localhost JOIN &local")

    def test_long_channel_name_rejected(self):
        c = self.client("alice")
        c.send("JOIN #" + "x" * 60)
        c.expect_code(403)


if __name__ == "__main__":
    unittest.main()
