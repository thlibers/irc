"""TOPIC : lecture (331/332), changement broadcaste, protections +t."""

import unittest

from harness import IrcTestCase


class TestTopic(IrcTestCase):

    def test_topic_query_empty(self):
        c = self.client("alice")
        c.join("#alpha")
        c.drain()
        c.send("TOPIC #alpha")
        c.expect_code(331)

    def test_set_then_query_topic(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()

        alice.send("TOPIC #alpha :hello topic")
        alice.expect(r":alice!alice@localhost TOPIC #alpha :hello topic")

        alice.send("TOPIC #alpha")
        alice.expect(r":ircserv 332 alice #alpha :hello topic")

    def test_new_joiner_sees_topic(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        alice.send("TOPIC #alpha :the rules")
        alice.drain()

        bob = self.client("bob")
        bob.join("#alpha")
        bob.expect(r":ircserv 332 bob #alpha :the rules")

    def test_topic_change_broadcast_to_members(self):
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()

        alice.send("TOPIC #alpha :fresh news")
        bob.expect(r":alice!alice@localhost TOPIC #alpha :fresh news")

    def test_topic_nonexistent_channel(self):
        c = self.client("alice")
        c.send("TOPIC #void")
        c.expect_code(403)

    def test_topic_from_non_member(self):
        c = self.client("alice")
        self.client("bob").join("#alpha")
        c.send("TOPIC #alpha :i decide")
        c.expect_code(442)

    def test_topic_no_parameter(self):
        c = self.client("alice")
        c.send("TOPIC")
        c.expect_code(461)

    def test_topic_locked_needs_operator(self):
        """Avec +t seul un operateur change le topic (482 sinon)."""
        alice = self.client("alice")
        alice.join("#alpha")
        alice.drain()
        alice.send("MODE #alpha +t")
        alice.drain()

        bob = self.client("bob")
        bob.join("#alpha")
        bob.drain()
        bob.send("TOPIC #alpha :hijack attempt")
        bob.expect_code(482)

        # et l'operateur, lui, peut toujours
        alice.send("TOPIC #alpha :official topic")
        alice.expect(r":alice!alice@localhost TOPIC #alpha :official topic")

    def test_long_topic_truncated(self):
        """Un topic plus long que TOPICLEN (256) est coupe sans crash."""
        c = self.client("alice")
        c.join("#alpha")
        c.drain()
        c.send("TOPIC #alpha :" + "x" * 300)
        line = c.expect(r":alice!alice@localhost TOPIC #alpha :x+")
        topic = line.split(" :", 1)[1].rstrip("\r")
        self.assertLessEqual(len(topic), 256)


if __name__ == "__main__":
    unittest.main()
