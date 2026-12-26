"""Asset-free x86 defaults and local service cases for the M0 networking baseline."""

import hashlib
import unittest

from check_retail_matchmaking import verify
from local_network import LocalNetwork, Session
from sep27_matchmaking import defaults


# Local revision IDs over the selected initialised fields, in probe order.
VERSIONS = (
    "3ab3babfa14d534489c2792cc005229b23c03bac40b1898ed268ae662731f63e",
    "f89e2ae24b771e2061d10cd0a2141f19b392b5eedc4a9672859fab7400c30013",
)


class NetworkServices(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.blocks, cls.limit, cls.hoppers = defaults()

    def setUp(self):
        self.service = LocalNetwork(VERSIONS, self.hoppers, self.limit)
        self.service.sign_in(0, "host")
        self.service.sign_in(1, "friend")

    def request(self, controller, operation, *args):
        return self.service.complete(self.service.begin(controller, operation, *args))

    def test_sep27_defaults(self):
        for index, hopper_data in enumerate((False, True)):
            data = b"".join(v for k, v in self.blocks.items() if k.startswith("hopper") == hopper_data)
            self.assertEqual(hashlib.sha256(data).hexdigest(), VERSIONS[index])
        self.assertEqual(self.limit, 50)
        self.assertEqual(self.hoppers, [
            (1, 1, 4, 8, 1, 1, 30000, 150000),
            (2, 1, 6, 8, 1, 4, 30000, 150000),
            (3, 1, 2, 2, 1, 1, 30000, 120000),
            (4, 1, 10, 16, 1, 5, 45000, 300000),
            (25, 1, 6, 8, 3, 4, 0, 120000),
            (26, 1, 12, 16, 6, 8, 0, 120000),
            (5, 0, 4, 8, 1, 8, 30000, 150000),
        ])

    def test_detect_changed_shipping_rule(self):
        changed = self.blocks.copy()
        changed["hopper 2"] = bytes(len(changed["hopper 2"]))
        with self.assertRaisesRegex(ValueError, "hopper 2 .*Profile .*Shipping"):
            verify(self.blocks, changed)

    def test_squad_limits(self):
        for index, rule in enumerate(self.hoppers):
            with self.subTest(hopper=index):
                self.service.directory = [Session(7, index, 20, rule.maximum_players)]
                for size in (rule.minimum_squad, rule.maximum_squad):
                    self.assertEqual(self.request(0, "search", index, 20, size), (7,))
                for size in (rule.minimum_squad - 1, rule.maximum_squad + 1):
                    self.assertEqual(self.request(0, "search", index, 20, size), "invalid squad")
        self.assertEqual(self.request(0, "search", -1, 20, 1), "invalid hopper")

    def test_candidate_filtering_before_limit(self):
        self.service.directory = [
            Session(90, 3, 20, 8), Session(91, 1, 20, 1), Session(92, 1, 18, 2), Session(93, 1, 22, 2),
            *(Session(i, 1, 21 if i % 2 else 19, 2) for i in reversed(range(51))),
            Session(99, 1, 20, 2),
        ]
        result = self.request(0, "search", 1, 20, 2, 19, 21)
        self.assertEqual(result, (99, *range(50, 1, -1)))
        self.assertEqual(self.request(0, "search", 1, 20, 2, 22), (93,))
        self.assertEqual(self.request(0, "search", 1, 20, 2, None, 18), (92,))
        self.assertEqual(self.request(0, "search", 1, 22, 2)[0], 93)

    def test_invitation_permissions_and_controller_change(self):
        service = self.service
        self.assertEqual(self.request(0, "create"), "ok")
        self.assertEqual(self.request(1, "accept"), "denied")
        invitation = service.begin(0, "invite", "friend")
        service.restricted.add("friend")
        self.assertEqual(service.complete(invitation), "denied")
        self.assertEqual(self.request(1, "notifications"), "restricted")
        service.restricted.clear()
        self.assertEqual(self.request(0, "invite", "friend"), "ok")
        self.assertEqual(self.request(1, "notifications"), ("host",))
        accept = service.begin(1, "accept")
        pending = service.begin(0, "invite", "friend")
        service.sign_out(1)
        service.sign_in(1, "friend")
        self.assertEqual(service.complete(pending), "discarded")
        service.sign_in(1, "other")
        self.assertEqual(service.complete(accept), "discarded")
        self.assertEqual(self.request(1, "notifications"), ())
        self.assertEqual(self.request(1, "accept"), "denied")
        self.assertEqual(self.request(0, "invite", "friend"), "offline")
        self.assertEqual(self.request(0, "invite", "other"), "ok")
        self.assertEqual(self.request(1, "accept"), "ok")
        self.assertEqual(service.party, ["host", "other"])
        self.assertEqual(self.request(1, "notifications"), ())
        self.assertEqual(self.request(1, "invite", "friend"), "denied")

    def test_timeout_cancel_and_recovery(self):
        service = self.service
        slow = service.begin(0, "create", timeout=10)
        cancelled = service.begin(1, "create")
        self.assertTrue(service.cancel(cancelled))
        self.assertEqual(service.advance(9), [])
        self.assertEqual(service.advance(1), [slow])
        self.assertEqual(service.complete(slow), "discarded")
        self.assertEqual(service.complete(cancelled), "discarded")
        self.assertEqual(self.request(1, "create"), "ok")
        late = service.begin(1, "invite", "host")
        service.sign_out(1)
        service.sign_in(1, "friend")
        self.assertEqual(self.request(1, "create"), "ok")
        self.assertEqual(service.complete(late), "discarded")
        self.assertEqual(self.request(0, "notifications"), ())
        search = service.begin(1, "search", 0, 20, 1)
        service.end_session()
        self.assertEqual(service.complete(search), "discarded")
        self.assertEqual(self.request(0, "create"), "ok")

    def test_report_retries_do_not_settle_disputes(self):
        self.request(0, "create")
        standings = ("host", "friend")
        for versions in (("old", VERSIONS[1]), (VERSIONS[0], "old")):
            self.assertEqual(self.request(0, "report", 7, 2, versions, standings), "rules changed")
        self.assertEqual(self.request(0, "report", 7, 6, VERSIONS, standings), "unranked")
        self.assertFalse(self.service.reports)
        self.assertEqual(self.request(0, "report", 7, 2, VERSIONS, standings), "ok")
        self.assertEqual(self.request(0, "report", 7, 2, VERSIONS, standings), "duplicate")
        self.assertEqual(self.request(0, "report", 7, 2, VERSIONS, standings[::-1]), "conflict")
        self.assertEqual(self.service.reports, {(7, "host"): (2, VERSIONS, standings)})
