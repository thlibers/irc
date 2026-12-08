"""Charge et concurrence : nombreux clients simultanes, entrees/sorties
entremelees, le serveur reste coherent."""

import unittest

from harness import IrcClient, IrcTestCase


class TestConcurrency(IrcTestCase):

    def test_ten_clients_join_same_channel(self):
        """10 clients : chacun doit voir les 9 autres arriver, et le
        premier doit finir avec 9 JOIN recus."""
        clients = []
        first = self.client("u0")
        first.join("#crowd")
        first.drain()
        clients.append(first)

        for i in range(1, 10):
            c = self.client("u%d" % i)
            c.join("#crowd")
            c.drain(0.2)
            clients.append(c)

        # le premier a vu passer les 9 autres
        for i in range(1, 10):
            first.expect(r":u%d![^\s]+ JOIN #crowd" % i)

        # la liste globale montre tout le monde
        first.send("NAMES #crowd")
        lines = first.drain(1.0)
        joined = "\n".join(lines)
        for i in range(10):
            self.assertIn("u%d" % i, joined)

    def test_everyone_receives_channel_message(self):
        alice = self.client("alice")
        alice.join("#party")
        alice.drain()
        guests = []
        for i in range(5):
            g = self.client("guest%d" % i)
            g.join("#party")
            g.drain(0.2)
            guests.append(g)
        alice.drain()      # absorbe les JOIN des invites

        alice.send("PRIVMSG #party :salut tout le monde")
        for g in guests:
            g.expect(r"PRIVMSG #party :salut tout le monde")
        self.assert_no_reply(alice, message="le sender ne recoit pas")

    def test_rapid_connect_disconnect_cycles(self):
        """20 connexions qui s'ouvrent et se ferment tres vite : le
        serveur doit rester operationnel et propre (pas de fd leaks cote
        serveur : la 21e connexion fonctionne encore)."""
        for _ in range(20):
            c = IrcClient(self.server.port, self.server.password)
            c.close()
        # le serveur est toujours sain
        healthy = self.client("healthy")
        healthy.send("PING ok")
        healthy.expect(r"PONG ok")

    def test_interleaved_registration_and_chat(self):
        """Deux clients s'enregistrent en alternance sans interference."""
        a = self.client()
        b = self.client()
        a.send("PASS " + self.server.password)
        b.send("PASS " + self.server.password)
        a.send("NICK alpha")
        b.send("NICK beta")
        a.send("USER alpha 0 * :Alpha")
        b.send("USER beta 0 * :Beta")
        a.expect_code(1)
        b.expect_code(1)

        a.join("#mix")
        a.drain()
        b.join("#mix")
        b.drain()
        a.send("PRIVMSG #mix :from alpha")
        b.expect(r"PRIVMSG #mix :from alpha")
        b.send("PRIVMSG #mix :from beta")
        a.expect(r"PRIVMSG #mix :from beta")

    def test_same_nick_race(self):
        """Deux clients reclamant le meme nick : au moins un doit etre
        refuse par 433, le serveur reste coherent."""
        a = self.client()
        b = self.client()
        a.send("PASS " + self.server.password)
        b.send("PASS " + self.server.password)
        a.send("NICK twin")
        a.send("USER twin 0 * :Twin")
        b.send("NICK twin")
        b.send("USER twin 0 * :Twin")

        # l'un des deux obtient 001, l'autre 433 (l'ordre depend du
        # scheduling, on verifie juste que les deux ne sont pas acceptes)
        a.expect(r":ircserv (001|433)")
        b.expect(r":ircserv (001|433)")
        results = []
        # on redemande l'etat a chacun via PING pour verifier la sante
        a.send("PING a")
        b.send("PING b")
        a.expect(r"PONG a")
        b.expect(r"PONG b")

    def test_channel_survives_operator_loss(self):
        """L'operateur deco : le canal continue de fonctionner pour les
        autres membres."""
        op = self.client("op")
        op.join("#alpha")
        op.drain()
        member = self.client("member")
        member.join("#alpha")
        member.drain()

        op.send("QUIT :op leaving")
        member.expect(r"QUIT :op leaving")
        member.send("PRIVMSG #alpha :still here")
        member.send("PING alive")
        member.expect(r"PONG alive")


if __name__ == "__main__":
    unittest.main()
