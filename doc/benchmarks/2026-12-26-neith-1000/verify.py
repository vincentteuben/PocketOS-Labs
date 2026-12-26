#!/usr/bin/env python3
"""Verify the frozen GitHub 1,000-node evidence without starting a guest."""
import hashlib
import json
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent
NAME = "github-run-51885325370.jsonl"
EXPECTED_SHA256 = "95ea7560d8314a2f040378386eaab84e44bacf32a349b8e1ae14420cf2824e7a"
CORE = "fac3bce1d87224370fe5f2c042545f73f8de8db7"
NEITH = "96804988a99f1d42095b894b96d19485ffdf7cf1"
SMALL = "upstream-small"
P128 = "experimental-128-sources"
P1024 = "experimental-1024-sources"
EXPECTED_CASES = {
    (SMALL, "burst"), (SMALL, "broadcast"), (SMALL, "multihop"),
    (SMALL, "saturation"), (SMALL, "storm"), (SMALL, "fan_in"),
    (P128, "fan_in"), (P1024, "fan_in"), (P1024, "storm"),
}
EXPECTED_DELIVERIES = {
    (SMALL, "1000-origin-neighbor-bursts"): (10000, 10000),
    (SMALL, "single-source-broadcast"): (48600, 51200),
    (SMALL, "eight-sources-6-to-14-hops"): (200, 200),
    (SMALL, "20000-max-size-no-rx-service"): (3423, 20000),
    (SMALL, "same-network-post-overload"): (1000, 1000),
    (SMALL, "1000-simultaneous-broadcast-origins"): (8000, 361760),
    (SMALL, "999-origin-paced-star"): (24, 2997),
    (P128, "999-origin-paced-star"): (384, 2997),
    (P1024, "999-origin-paced-star"): (2997, 2997),
    (P1024, "1000-simultaneous-broadcast-origins"): (170898, 361760),
}


def require(condition, message):
    if not condition:
        raise SystemExit("FAIL: " + message)


def main():
    data = (ROOT / NAME).read_bytes()
    require(hashlib.sha256(data).hexdigest() == EXPECTED_SHA256,
            "historical JSONL changed")
    require((ROOT / "SHA256SUMS").read_text().strip() ==
            f"{EXPECTED_SHA256}  {NAME}", "checksum manifest changed")
    rows = [json.loads(line) for line in data.splitlines()]
    require(Counter(row["stage"] for row in rows) ==
            Counter(boot=9, phase=10, complete=9), "record count")

    def key(row):
        return row["profile"], row["scenario"]

    complete = {key(row): row for row in rows if row["stage"] == "complete"}
    boots = {key(row): row["boot"] for row in rows if row["stage"] == "boot"}
    require(set(complete) == set(boots) == EXPECTED_CASES, "case inventory")
    phases = {}
    for case, row in complete.items():
        b = row["boot"]
        require(b == boots[case], f"{case}: boot record mismatch")
        require(row["core_commit"] == CORE and row["neith_commit"] == NEITH,
                f"{case}: pinned dependencies")
        require(b["count"] == b["distinct_euids"] == b["distinct_memories"] ==
                b["headless_status_matches"] == row["topology"]["nodes"] == 1000,
                f"{case}: independent guest count")
        require(b["registry_matches"] == 2000, f"{case}: registry checks")
        require(b["guest_linear_bytes"] == 655360000 and
                row["guest_linear_bytes_end"] == 655360000,
                f"{case}: guest memory")
        require(row["topology"]["links"] == (999 if case[1] == "fan_in" else 1935)
                and row["topology"]["hop_budget"] == 16,
                f"{case}: topology")
        require(row["queue_capacity_bytes"] == 4096, f"{case}: radio capacity")
        require(row["phases"] == [x["phase"] for x in rows
                                  if x["stage"] == "phase" and key(x) == case],
                f"{case}: phase record mismatch")

        for phase in row["phases"]:
            pkey = case[0], phase["name"]
            require(pkey not in phases, f"{pkey}: repeated phase")
            phases[pkey] = phase
            require(phase["duplicates"] == phase["invalid_packets"] ==
                    phase["queued_after_bytes"] == phase["drain_limit_hits"] == 0,
                    f"{pkey}: integrity or drainage")
            require(phase["locally_accepted_packets"] +
                    phase["locally_rejected_packets"] == phase["offered_packets"],
                    f"{pkey}: offered packet accounting")
            require(phase["unique_deliveries"] + phase["missing_deliveries"] ==
                    phase["expected_deliveries"], f"{pkey}: delivery accounting")
            require(phase["rx_packets"] == phase["unique_deliveries"],
                    f"{pkey}: RX accounting")
            require(phase["radio_peak_queue_bytes_lifetime"] <= 4096,
                    f"{pkey}: queue bound")
            if case[1] == "fan_in":
                require(phase["radio_tx_rejected"] == 0,
                        f"{pkey}: fan-in backpressure")
            require((phase["unique_deliveries"], phase["expected_deliveries"]) ==
                    EXPECTED_DELIVERIES.get(pkey), f"{pkey}: historical baseline")

    require(set(phases) == set(EXPECTED_DELIVERIES), "phase inventory")
    require(sum(p["offered_packets"] for p in phases.values()) == 42291,
            "total offered")
    require(sum(p["expected_deliveries"] for p in phases.values()) == 814911,
            "total expected")
    require(sum(p["unique_deliveries"] for p in phases.values()) == 245526,
            "total verified deliveries")
    require(sum(p["missing_deliveries"] for p in phases.values()) == 569385,
            "total missing deliveries")
    print("PASS: archive SHA-256; 28 records; 9 cases; 10 phases")
    print("PASS: 1,000 guests per case; independent EUIDs/memories; exact Core/NEITH pins")
    print("PASS: 42,291 offers; 245,526 verified deliveries; 569,385 missing; 0 duplicate/invalid")
    print("PASS: 4,096-byte FIFO bounds and empty queues after each phase")
    print("Offline evidence verification only: no runtime or benchmark executed.")


if __name__ == "__main__":
    main()
