"""PASS / NICK / USER : l'enregistrement complet et ses erreurs."""

import re
import unittest

from harness import IrcTestCase, SERVER_NAME


class TestRegistration(IrcTestCase):

    def test_full_registration_burst(self):
        """PASS+NICK+USER -> burst 001,002,003,004,005 puis 422."""
        c = self.client()
        lines = c.register("alice")
        codes = [l.split()[1] for l in lines if l.startswith(":" + SERVER_NAME)]
        self.assertEqual(codes, ["001", "002", "003", "004", "005", "422"])

    def test_welcome_targets_the_nick(self):
        """Le champ <client> du 001 doit contenir le nick (fix irssi)."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK alice")
        c.send("USER alice 0 * :Alice")
        line = c.expect_code(1)
        self.assertTrue(line.startswith(":" + SERVER_NAME + " 001 alice "),
                        "001 mal cible : %r" % line)

    def test_welcome_mentions_hostmask(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK zig")
        c.send("USER zg 0 * :Zig")
        line = c.expect_code(1)
        self.assertIn("zig!zg@", line)

    def test_nick_before_user_then_user_last(self):
        """Ordre inverse : USER d'abord, la registration se fait au NICK."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("USER u 0 * :U")
        c.send("NICK bob")
        c.expect_code(1, desc="001 quand NICK complete la registration")

    def test_no_password_no_registration(self):
        """Sans PASS : jamais de 001, et les commandes refusent (451)."""
        c = self.client()
        c.send("NICK alice")
        c.send("USER a 0 * :A")
        c.send("JOIN #a")                 # commande non autorisee -> 451
        c.expect_code(451)
        # et surtout aucun 001 n'est jamais arrive
        seen = "\n".join(c.drain())
        self.assertNotIn(":" + SERVER_NAME + " 001", seen)

    def test_wrong_password(self):
        c = self.client()
        c.send("PASS mauvais")
        c.expect_code(464)

    def test_commands_refused_before_registration(self):
        """JOIN/PRIVMSG/NAMES avant l'enregistrement -> 451 a chaque fois."""
        c = self.client()
        for command in ("JOIN #a", "PRIVMSG x :y", "NAMES", "PART #a"):
            c.send(command)
            c.expect_code(451, desc=command)

    def test_registration_commands_allowed_before_registration(self):
        """PASS/NICK/USER/CAP/PING sont autorises avant l'enregistrement."""
        c = self.client()
        c.send("PING tok")
        self.assertTrue(c.expect(r"PONG").startswith(":" + SERVER_NAME))
        c.register("alice")

    def test_nick_twice_while_registered(self):
        """Changer de nick apres enregistrement doit rester possible sans
        casser la session (pas de second 001 attendu)."""
        c = self.client("alice")
        c.send("NICK alice2")
        # le serveur doit rester utilisable : PING repond
        c.send("PING after")
        c.expect(r"PONG after")

    def test_nick_already_in_use(self):
        self.client("alice")
        other = self.client()
        other.send("PASS " + self.server.password)
        other.send("NICK alice")
        other.expect_code(433)
        # et un autre nick passe ensuite
        other.send("NICK alice2")
        other.send("USER a2 0 * :A2")
        other.expect_code(1)

    def test_nick_taken_case_insensitive(self):
        """ALICE et alice sont le meme nick : le second doit etre refuse."""
        self.client("alice")
        other = self.client()
        other.send("PASS " + self.server.password)
        other.send("NICK ALICE")
        other.expect_code(433)

    def test_nick_erroneous(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        for bad in ("123abc", "9lives", "toolongnickname", "a$b", "[bob]"):
            c.send("NICK " + bad)
            c.expect_code(432, desc="NICK %r" % bad)

    def test_nick_valid_specials(self):
        """Les caracteres speciaux RFC sont acceptes dans un nick."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK a[b]`c")
        c.send("USER u 0 * :U")
        c.expect_code(1)

    def test_nick_no_parameter(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK")
        c.expect_code(431)

    def test_nick_empty_parameter(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK :")
        c.expect_code(431)

    def test_user_not_enough_parameters(self):
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK alice")
        c.send("USER a 0")            # il manque le '*' et le realname
        c.expect_code(461)
        c.send("USER a 0 *")          # pas de realname du tout
        c.expect_code(461)

    def test_user_with_at_sign_rejected(self):
        """Le username ne peut pas contenir de '@' (RFC 1459 4.1.3)."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK alice")
        c.send("USER a@b 0 * :A")
        c.expect_code(468)

    def test_user_twice_after_registration(self):
        c = self.client("alice")
        c.send("USER u 0 * :Again")
        c.expect_code(462)

    def test_pass_twice_after_registration(self):
        c = self.client("alice")
        c.send("PASS " + self.server.password)
        c.expect_code(462)

    def test_lowercase_commands_work(self):
        """Les commandes IRC sont insensibles a la casse."""
        c = self.client()
        c.send("pass " + self.server.password)
        c.send("nick lower")
        c.send("user low 0 * :Low")
        c.expect_code(1)

    def test_commands_case_insenstive_mixed(self):
        c = self.client()
        c.send("PaSs " + self.server.password)
        c.send("NiCk mixed")
        c.send("UsEr mixed 0 * :M")
        c.expect_code(1)

    def test_utf8_realname(self):
        """Un realname UTF-8 ne doit rien casser."""
        c = self.client()
        c.send("PASS " + self.server.password)
        c.send("NICK uni")
        c.send("USER uni 0 * :Ünïcødé Test")
        c.expect_code(1)

    def test_password_trailing_spaces_trimmed(self):
        """Le PASS peut avoir des espaces du a un copier-coller."""
        c = self.client()
        c.send("PASS " + self.server.password + "   ")
        c.send("NICK trims")
        c.send("USER t 0 * :T")
        c.expect_code(1)


if __name__ == "__main__":
    unittest.main()
