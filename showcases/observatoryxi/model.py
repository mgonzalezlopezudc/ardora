# SPDX-License-Identifier: LGPL-3.0-or-later
"""One-sector components, on the integer minute grid of Observatory IX."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from heapq import heappop, heappush
from itertools import groupby

from showcases.observatoryix import run as ix
from observatoryviii import decisions

FRAME = 20
DEADLINE = 40
HORIZON = ix.DAYS * ix.FRAMES * FRAME
FORWARD_UJ = 1500


@dataclass(frozen=True)
class SensorField:
    seed: int
    case: ix.Case

    def generate(self):
        # The scorer owns the patches. Only the high flags enter transport.
        return ix.generate(self.seed, self.case)

    def batches(self, flags):
        ordered = sorted(flags, key=lambda x: (x[0], ix.draw(self.seed, x[0], "priority", x[1])))
        for frame, group in groupby(ordered, key=lambda x: x[0]):
            sites = [site for _, site in group]
            if (len(set(sites)) != len(sites) or not all(0 <= site < 64 for site in sites)
                    or frame < 0 or frame * FRAME + DEADLINE > HORIZON):
                raise ValueError("Invalid, duplicate or censored observation")
            yield frame, sites

    def hold(self, frame):
        draw = ix.draw(self.seed, frame, "backhaul")[0]
        return 45 if draw < 32 else 25 if draw < 64 else 0


@dataclass(frozen=True)
class IndexedLink:
    seed: int
    mode: str

    def __call__(self, frame, site, attempt=0):
        if self.mode in ("open", "closed"):
            return self.mode == "open"
        if self.mode not in ("shared", "independent"):
            raise ValueError("Unknown link")
        scope = None if self.mode == "shared" else site
        return ix.draw(self.seed, frame, "retry" if attempt else "loss", scope)[0] >= 64


class EnergyBudget:
    """Charge a fixed operation to a daily allowance for one device."""

    def __init__(self, cost_uj, daily_uj):
        self.cost = cost_uj
        self.limit = daily_uj
        self.spent = Counter()

    def charge(self, frame, device):
        key = frame // ix.FRAMES, device
        if self.limit is not None and self.spent[key] + self.cost > self.limit:
            return False
        self.spent[key] += self.cost
        return True


@dataclass(frozen=True)
class Policy:
    oldest_first: bool = False
    deadline: bool = False
    retry: bool = False
    relay_daily_uj: int | None = None


class Gateway:
    def __init__(self, capacity, policy):
        self.capacity = capacity
        self.policy = policy
        self.energy = EnergyBudget(FORWARD_UJ, policy.relay_daily_uj)
        self.pending = []
        self.latest = [-1] * 64

    def admit(self, now, frame, sites, arrival, slots):
        # X's lossless backhaul makes completed deliveries predictable.
        # A queued observation has no effect on shore age until it arrives.
        if self.policy.oldest_first:
            while self.pending and self.pending[0][0] <= now:
                _, previous, site = heappop(self.pending)
                self.latest[site] = max(previous, self.latest[site])
            sites = sorted(sites, key=self.latest.__getitem__)
        for site in sites:
            if self.policy.deadline and arrival - FRAME * frame > DEADLINE:
                yield site, "expired"
            elif not slots:
                yield site, "dropped"
            elif not self.energy.charge(frame, "gateway"):
                yield site, "relay_denied"
            else:
                slots -= 1
                if self.policy.oldest_first:
                    heappush(self.pending, (arrival, frame, site))
                yield site, "admitted"


def transport(seed, case, flags, policy=Policy(), *, link=None, hold=None, trace=None):
    """Offer one flag per site and frame. Return IX receipts and an operation ledger."""
    sensors = SensorField(seed, case)
    link = link if link is not None else IndexedLink(seed, case.link)
    hold = hold if hold is not None else sensors.hold
    radio = EnergyBudget(ix.ATTEMPT_UJ, case.radio_uj)
    gateway = Gateway(case.capacity, policy)
    counts = dict.fromkeys(("offered", "denied", "failed", "dropped", "expired",
                            "relay_denied", "retries", "retry_denied", "queue_min"), 0)
    receipts = []
    for frame, sites in sensors.batches(flags):
        delay = hold(frame)
        slots = gateway.capacity
        counts["offered"] += len(sites)
        for attempt in range(1 + policy.retry):
            start = FRAME * frame + 2 * attempt
            arrival = start + 1 + delay + 4
            if delay < 0 or arrival > HORIZON:
                raise ValueError("Invalid or censored delivery")
            valid, failed = [], []
            for site in sites:
                if not radio.charge(frame, site):
                    reason = "retry_denied" if attempt else "denied"
                    counts[reason] += 1
                    if trace is not None:
                        trace(start, reason, site, frame, attempt)
                    continue
                counts["retries"] += attempt
                success = link(frame, site, attempt)
                (valid if success else failed).append(site)
                if trace is not None:
                    trace(start, "transmit", site, frame, attempt, energy_uJ=ix.ATTEMPT_UJ)
                    trace(start + 1, "decoded" if success else "failed", site, frame, attempt)
            counts["failed"] += len(failed)
            for site, reason in gateway.admit(start + 1, frame, valid, arrival, slots):
                if trace is not None:
                    trace(start + 1, reason, site, frame, attempt)
                if reason != "admitted":
                    counts[reason] += 1
                    continue
                slots -= 1
                receipts.append((arrival, site, frame, 1))
                counts["queue_min"] += delay
                if trace is not None:
                    trace(arrival - 4, "forward", site, frame, attempt,
                          energy_uJ=FORWARD_UJ, queue_min=delay)
                    trace(arrival, "received", site, frame, attempt, age_min=arrival - frame * FRAME)
            # One ideal NACK round. Request at most one retry per open slot,
            # only if the repeat can still reach shore by the deadline.
            sites = failed[:slots] if arrival + 2 <= frame * FRAME + DEADLINE else []
            if not sites:
                break
    receipts.sort(key=lambda x: x[0])
    attempts = counts["offered"] - counts["denied"] + counts["retries"]
    outcomes = sum(counts[k] for k in ("failed", "dropped", "expired", "relay_denied"))
    if (attempts != outcomes + len(receipts) or radio.spent.total() != attempts * ix.ATTEMPT_UJ
            or len(receipts) * FORWARD_UJ != gateway.energy.spent.total()
            or len({(i, f) for _, i, f, _ in receipts}) != len(receipts)):
        raise ValueError("Unbalanced transport ledger or duplicate receipt")
    counts.update(received=len(receipts), radio_uJ=radio.spent.total(),
                  sensing_uJ=ix.SAMPLE_UJ * 64 * ix.FRAMES * ix.DAYS,
                  relay_uJ=gateway.energy.spent.total())
    return tuple(receipts), counts


class History:
    """Store fresh frame numbers per site, including overtaken observations."""

    def __init__(self):
        self.seen = defaultdict(set)
        self.minute = -1

    def observe(self, now, site, frame):
        if now < self.minute or frame < 0 or frame * FRAME > now or not 0 <= site < 64:
            raise ValueError("Invalid receipt or time reversal")
        self.minute = now
        stamps = self.fresh(site)
        if now - FRAME * frame > DEADLINE or frame in stamps:
            return False
        stamps.add(frame)
        return True

    def fresh(self, site):
        stamps = self.seen[site]
        while stamps and self.minute - FRAME * min(stamps) > DEADLINE:
            stamps.remove(min(stamps))
        return stamps


def detect(receipts, rule="reconstruct", trace=None):
    """Warn at the triggering receipt. Never backdate a reconstructed warning."""
    if rule in decisions.RULES:
        return list(decisions.decide(receipts, rule))
    if rule not in ("reconstruct", "tolerant"):
        raise ValueError("Unknown detector")
    history = History()
    warnings = []
    last = -120
    for now, site, frame, route in receipts:
        if not history.observe(now, site, frame) or now - last < 120:
            continue
        peers = [p for p in decisions.PEERS[site] if history.fresh(p)]
        if len(peers) >= 2:
            reason = "triple"
            witnesses = [(site, frame), *((p, max(history.fresh(p))) for p in peers[:2])]
        elif peers:
            peer = peers[0]
            # Both possible adjacent-frame windows include the new receipt.
            for end in (frame + 1, frame):
                witnesses = [(p, f) for f in (end, end - 1) for p in (site, peer)
                             if f in history.fresh(p)]
                if len(witnesses) >= (3 if rule == "tolerant" else 4):
                    reason = "persistent" if len(witnesses) == 4 else "missing-one"
                    break
            else:
                continue
        else:
            continue
        last = now
        warnings.append((now, reason, witnesses, route))
        if trace is not None:
            trace(now, "warning", site, frame, None, reason=reason, witnesses=witnesses)
    return warnings
