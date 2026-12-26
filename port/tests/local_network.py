"""Deterministic service fixture. No sockets, real accounts or persistent data."""

from typing import NamedTuple


class Session(NamedTuple):
    identifier: int
    hopper: int
    skill: int
    slots: int


class LocalNetwork:
    """One local party and an ordered, scripted session directory."""

    def __init__(self, versions, hoppers, limit):
        self.versions = versions
        self.hoppers = hoppers
        self.limit = limit
        self.directory = []
        self.controllers = {}
        self.restricted = set()
        self.party = []
        self.invites = set()
        self.reports = {}
        self.clans = {}
        self.statistics = {}
        self.now = 0
        self.sequence = 0
        self.pending = {}

    def sign_in(self, controller, user):
        if user in self.controllers.values():
            raise ValueError("account already active")
        self.sign_out(controller)
        self.controllers[controller] = user

    def sign_out(self, controller):
        user = self.controllers.pop(controller, None)
        if user is None:
            return
        if user in self.party:
            self.end_session()
        self.invites.discard(user)
        for key, (owner, _, operation, args) in list(self.pending.items()):
            if owner == user or (operation == "invite" and args == (user,)):
                self.cancel(key)

    def end_session(self):
        self.pending.clear()
        self.party.clear()
        self.invites.clear()

    def disconnect(self):
        self.end_session()
        self.controllers.clear()

    def begin(self, controller, operation, *args, timeout=1000):
        user = self.controllers[controller]
        self.sequence += 1
        self.pending[self.sequence] = user, self.now + timeout, operation, args
        return self.sequence

    def cancel(self, task):
        return self.pending.pop(task, None) is not None

    def advance(self, milliseconds):
        if milliseconds < 0:
            raise ValueError("clock cannot run backwards")
        self.now += milliseconds
        expired = [key for key, (_, deadline, _, _) in self.pending.items() if deadline <= self.now]
        for key in expired:
            self.cancel(key)
        return expired

    def complete(self, task):
        # The test controls delivery order. Only a live request can change state.
        request = self.pending.pop(task, None)
        if request is None:
            return "discarded"
        user, _, operation, args = request
        if user in self.restricted:
            return "restricted"
        if operation == "create":
            if self.party:
                return "busy"
            self.party.append(user)
        elif operation == "invite":
            target, = args
            if not self.party or self.party[0] != user or target in self.party or target in self.restricted:
                return "denied"
            if target not in self.controllers.values():
                return "offline"
            self.invites.add(target)
        elif operation == "notifications":
            return tuple(self.party[:1]) if user in self.invites else ()
        elif operation == "accept":
            if user not in self.invites:
                return "denied"
            self.invites.remove(user)
            self.party.append(user)
        elif operation == "search":
            return self.search(*args)
        elif operation == "statistics":
            hopper, = args
            if not 0 <= hopper < len(self.hoppers):
                return "invalid hopper"
            rule = self.hoppers[hopper]
            if rule.clan_based:
                if user not in self.clans:
                    return "no clan"
                return self.statistics.get(("clan", self.clans[user], rule.board))
            return self.statistics.get(("player", user, rule.board))
        elif operation == "report":
            instance, hopper, versions, standings = args
            if user not in self.party or not 0 <= hopper < len(self.hoppers):
                return "denied"
            if versions != self.versions:
                return "rules changed"
            if not self.hoppers[hopper].ranked:
                return "unranked"
            # Retain one observation per reporter. Never adjudicate a dispute here.
            key = instance, user
            report = hopper, versions, standings
            if key in self.reports:
                return "duplicate" if self.reports[key] == report else "conflict"
            self.reports[key] = report
        else:
            raise ValueError(operation)
        return "ok"

    def search(self, hopper, average, size, minimum=None, maximum=None):
        if not 0 <= hopper < len(self.hoppers):
            return "invalid hopper"
        rule = self.hoppers[hopper]
        if not rule.minimum_squad <= size <= rule.maximum_squad:
            return "invalid squad"
        # Provisional policy. Filter before truncation, keep input order on ties.
        eligible = [s for s in self.directory if s.hopper == hopper and s.slots >= size
                    and (minimum is None or s.skill >= minimum)
                    and (maximum is None or s.skill <= maximum)]
        eligible.sort(key=lambda s: abs(s.skill - average))
        return tuple(s.identifier for s in eligible[:self.limit])
