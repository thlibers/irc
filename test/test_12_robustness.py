"""Robustesse du parseur et de la boucle serveur : lignes mal formees,
fragmentation, debordements, clients mal eleves."""

import socket
import unittest

from harness import IrcClient, IrcTestCase


class TestRobustness(IrcTestCase):

    def test_unknown_command(self):
        c = self.client("alice")
        c.send("FLYING SPAGHETTI MONSTER")
        c.expect_code(421)

    def test_empty_line_is_ignored(self):
        c = self.client("alice")
        c.send("")
        c.send("")
        self.assert_no_reply(c, message="les lignes vides ne repondent rien")
        # la connexion est toujours fonctionnelle
        c.send("PING alive")
        c.expect(r"PONG alive")

    def test_extra_spaces_between_parameters(self):
        c = self.client("alice")
        c.send("JOIN    #spaced")
        c.expect(r":alice!alice@localhost JOIN #spaced")

    def test_command_fragmented_across_packets(self):
        """Une commande coupee en deux doit etre reassemblee."""
        c = self.client()
        c.send_raw(b"PA")
        c.send_raw(b"SS " + self.server.password.encode() + b"\r\nNI")
        c.send_raw(b"CK frag\r\nUSER frag 0 * :Frag\r\n")
        c.expect_code(1, desc="registration reassemblee")

    def test_many_commands_in_one_packet(self):
        """Un seul paquet TCP qui contient dix lignes : tout est traite."""
        c = self.client()
        lines = ["PASS " + self.server.password, "NICK burst", "USER b 0 * :B"]
        for i in range(7):
            lines.append("PING tick%d" % i)
        c.send_raw(("\r\n".join(lines) + "\r\n").encode())
        for i in range(7):
            c.expect(r"PONG tick%d" % i)

    def test_oversized_line_does_not_kill_connection(self):
        """Une ligne de 2000 caracteres : pas de crash, le serveur suit."""
        c = self.client("alice")
        c.send("PRIVMSG alice :" + "a" * 2000)
        c.drain()
        c.send("PING still_alive")
        c.expect(r"PONG still_alive")

    def test_oversized_nick_rejected(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK " + "a" * 100)
        c.expect_code(432)

    def test_binary_garbage_does_not_crash(self):
        """Des octets binaires aleatoires ne doivent pas tuer le serveur."""
        c = self.client()
        c.send_raw(bytes(range(1, 256)))
        c.send_raw(b"\r\n")
        c.drain()
        # le serveur doit toujours repondre a un nouveau client propre
        fresh = self.client("survivor")
        fresh.send("PING ok")
        fresh.expect(r"PONG ok")

    def test_colon_only_line(self):
        c = self.client("alice")
        c.send(":")
        c.send("PING ok")
        c.expect(r"PONG ok")

    def test_command_is_case_insensitive_after_registration(self):
        c = self.client("alice")
        c.send("join #case")
        c.expect(r":alice!alice@localhost JOIN #case")

    def test_rapid_fire_messages(self):
        """30 messages d'affilee : le serveur traite tout dans l'ordre."""
        alice = self.client("alice")
        alice.join("#flood")
        alice.drain()
        bob = self.client("bob")
        bob.join("#flood")
        bob.drain()

        for i in range(30):
            alice.send("PRIVMSG #flood :msg %02d" % i)
        for i in range(30):
            bob.expect(r"PRIVMSG #flood :msg %02d\s*$" % i)

    def test_abrupt_close_with_pending_data(self):
        """Un client qui envoie puis ferme tout de suite : le serveur doit
        survivre et broadcaster le QUIT par defaut."""
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.send("PRIVMSG #alpha :bye")
        alice.close()
        bob.expect(r"QUIT :Client quit\s*$")

    def test_half_open_connection_does_not_block_others(self):
        """Un client muet ne doit pas empecher les autres de discuter."""
        self.client()                      # connecte, muet, non enregistre
        talker1 = self.client("t1")
        talker2 = self.client("t2")
        talker1.send("PRIVMSG t2 :ping?")
        talker2.expect(r"PRIVMSG t2 :ping\?")

    def test_null_byte_in_line(self):
        """Un \\0 au milieu d'une ligne ne doit rien casser."""
        c = self.client("alice")
        c.send_raw(b"JOIN #nul\x00chan\r\n")
        c.drain()
        c.send("PING after_nul")
        c.expect(r"PONG after_nul")

    def test_quit_then_reuse_same_nick(self):
        """Apres un QUIT, le nick redevient disponible."""
        alice = self.client("alice")
        alice.send("QUIT :bye")
        alice.wait_eof()

        clone = self.client()
        clone.send("PASS " + self.server.password)
        clone.send("NICK alice")
        clone.send("USER a 0 * :A")
        clone.expect_code(1, desc="le nick alice est libre apres le QUIT")


if __name__ == "__main__":
    unittest.main()
