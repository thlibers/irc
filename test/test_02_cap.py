"""Negotiation CAP (celle qu'utilisent irssi / hexchat au demarrage)."""

import unittest

from harness import IrcTestCase


class TestCap(IrcTestCase):

    def test_cap_ls_empty(self):
        """CAP LS -> liste vide : le serveur ne supporte aucune capabilite."""
        c = self.client()
        c.send("CAP LS")
        c.expect(r":ircserv CAP \* LS :$")

    def test_cap_ls_with_version(self):
        """La version optionnelle (CAP LS 302) est ignoree sans erreur."""
        c = self.client()
        c.send("CAP LS 302")
        c.expect(r":ircserv CAP \* LS :$")

    def test_cap_list_empty(self):
        c = self.client()
        c.send("CAP LIST")
        c.expect(r":ircserv CAP \* LIST :$")

    def test_cap_req_nak(self):
        """Aucune capacite supportee : toute REQ est refusee par un NAK."""
        c = self.client()
        c.send("CAP REQ :multi-prefix")
        c.expect(r":ircserv CAP \* NAK :multi-prefix")

    def test_cap_req_plain_parameter(self):
        """CAP REQ sans ':' doit aussi etre refuse proprement."""
        c = self.client()
        c.send("CAP REQ multi-prefix")
        c.expect(r":ircserv CAP \* NAK :multi-prefix")

    def test_cap_end_silent(self):
        """CAP END ne repond rien et laisse la registration continuer."""
        c = self.client()
        c.send("CAP END")
        self.assert_no_reply(c, message="apres CAP END")

    def test_cap_unknown_subcommand(self):
        c = self.client()
        c.send("CAP LSUGGESTS")
        c.expect_code(410)

    def test_cap_alone(self):
        """CAP sans sous-commande est malforme -> 410."""
        c = self.client()
        c.send("CAP")
        c.expect_code(410)

    def test_irssi_handshake(self):
        """Le dialogue exact d'irssi v1.4 : LS 302, END, puis enregistrement."""
        c = self.client()
        c.send("CAP LS 302")
        c.expect(r":ircserv CAP \* LS :$")
        c.send("CAP END")
        c.send("PASS " + self.server.password)
        c.send("NICK irssiuser")
        c.send("USER irssi_user 0 * :Irssi")
        line = c.expect_code(1)
        self.assertIn("irssi_user", line)

    def test_cap_then_normal_registration_both_orders(self):
        """CAP avant ou apres PASS/NICK/USER ne doit rien casser."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("CAP LS 302")
        c.expect(r":ircserv CAP \* LS :$")
        c.send("CAP END")
        c.send("NICK ordered")
        c.send("USER o 0 * :O")
        c.expect_code(1)


if __name__ == "__main__":
    unittest.main()
