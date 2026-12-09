#!/usr/bin/env python3
"""Check every NSE market-data endpoint from circular NSE/MSD/74019 (April 30, 2026).

Multicast feeds : joins each group on the given interface, listens for --duration seconds and reports
                  packets / bytes / rate. "NO DATA" means nothing arrived on that group.
TCP endpoints   : tick-by-tick recovery, order-snapshot recovery (TCP/IP and Solace ports). Only a TCP
                  connect is attempted; nothing is sent, so no recovery request is made.

Run it on the recording server, during market hours (most feeds are silent outside them):

    python3 check_exchange_ips.py --interface 10.234.31.134
    python3 check_exchange_ips.py --interface 10.234.31.134 --only MTBT-FO --duration 20
    python3 check_exchange_ips.py --interface 10.234.31.134 --csv result.csv

Uses only the Python standard library.
"""

import argparse
import csv
import select
import socket
import struct
import sys
import time
from concurrent.futures import ThreadPoolExecutor

# ----------------------------------------------------------------------------------------------------
# Endpoints from the circular. (group, feed, source, multicast ip, port)
# ----------------------------------------------------------------------------------------------------
MULTICAST = []


def add(group, feed, source, ip, port):
    MULTICAST.append((group, feed, source, ip, port))


# Annexure 1 A: combined broadcast (price volume 5 depth 1 s refresh)
for name, s1, s2 in [
    ("CM", ("239.50.50.11", 10811), ("239.50.50.16", 10816)),
    ("CD", ("239.50.50.72", 10872), ("239.50.50.77", 10877)),
    ("FO Stream A", ("239.50.50.21", 10821), ("239.50.50.26", 10826)),
    ("CO", ("239.50.50.51", 18051), ("239.50.50.56", 10856)),  # port 18051 exactly as printed in the circular
    ("SLBM", ("239.50.50.61", 10861), ("239.50.50.66", 10866)),
]:
    add("PV-COMBINED", name, "Source 1", *s1)
    add("PV-COMBINED", name, "Source 2", *s2)

# Annexure 1 B: stream-wise broadcast, CM streams 1-5 (+ common channel 239.50.51.200:15200)
for i in range(1, 6):
    add("PV-STREAM-CM", f"CM Stream {i}", "Source 1", f"239.50.51.{200 + i}", 15200 + i)
    add("PV-STREAM-CM", f"CM Stream {i}", "Source 2", f"239.50.51.{210 + i}", 15210 + i)
add("PV-STREAM-CM", "CM common", "Source 1/2", "239.50.51.200", 15200)

# Annexure 1 B: stream-wise broadcast, FO streams B..S (ids 1-18) (+ common channel 239.50.51.50:15050)
for i in range(1, 19):
    letter = chr(ord("A") + i)
    add("PV-STREAM-FO", f"FO Stream {letter} ({i})", "Source 1", f"239.50.51.{50 + i}", 15050 + i)
    add("PV-STREAM-FO", f"FO Stream {letter} ({i})", "Source 2", f"239.50.51.{150 + i}", 15150 + i)
add("PV-STREAM-FO", "FO common", "Source 1/2", "239.50.51.50", 15050)

# Annexure 1 C: Limit Price Protection range
add("LPP", "LPP FO", "Source 1", "239.55.55.21", 55021)
add("LPP", "LPP FO", "Source 2", "239.55.55.121", 55121)
add("LPP", "LPP COM", "Source 1", "239.55.55.51", 55051)

# Annexure 2 B: MTBT tick by tick. Source 2 is the delayed feed.
for i in range(1, 6):
    add("MTBT-CM", f"CM {i}", "Source 1", f"239.60.60.{40 + i}", 16640 + i)
    add("MTBT-CM", f"CM {i}", "Source 2", f"239.60.60.{30 + i}", 10630 + i)

for i in range(1, 19):
    if i <= 10:
        s1 = (f"239.70.70.{40 + i}", 17740 + i)
        s2 = (f"239.70.70.{30 + i}", 10830 + i)
    else:
        s1 = (f"239.70.70.{50 + i}", 17750 + i)
        s2 = (f"239.70.70.{60 + i}", 10860 + i)
    add("MTBT-FO", f"FO {i}", "Source 1", *s1)
    add("MTBT-FO", f"FO {i}", "Source 2", *s2)

for i in range(1, 3):
    add("MTBT-CD", f"CD {i}", "Source 1", f"239.80.80.{40 + i}", 18840 + i)
    add("MTBT-CD", f"CD {i}", "Source 2", f"239.80.80.{30 + i}", 10830 + i)

add("MTBT-CO", "CO 1", "Source 1", "239.90.90.41", 19941)
add("MTBT-CO", "CO 1", "Source 2", "239.90.90.51", 19951)

# (group, name, ip, port)
TCP = [
    # Annexure 2 C: tick-by-tick recovery
    ("TBT-RECOVERY", "CM recovery", "172.28.124.34", 10984),
    ("TBT-RECOVERY", "FO recovery", "172.28.124.30", 10990),
    ("TBT-RECOVERY", "CD recovery", "172.28.124.32", 10970),
    ("TBT-RECOVERY", "CO recovery", "172.19.125.84", 10960),
    # Annexure 2 D: order snapshot recovery over TCP/IP
    ("SNAPSHOT-TCP", "CM snapshot", "172.28.124.54", 11984),
    ("SNAPSHOT-TCP", "FO snapshot", "172.28.124.54", 11989),
    ("SNAPSHOT-TCP", "CD snapshot", "172.28.124.54", 11985),
    # Annexure 2 D: order snapshot via Solace (discontinued from June 06, 2026; port check only)
    ("SNAPSHOT-SOLACE", "CM Solace", "172.28.124.44", 10987),
    ("SNAPSHOT-SOLACE", "FO Solace", "172.28.124.40", 10986),
    ("SNAPSHOT-SOLACE", "CD Solace", "172.28.124.42", 10988),
]


# ----------------------------------------------------------------------------------------------------
# Checks
# ----------------------------------------------------------------------------------------------------
def now():
    """Local wall-clock time, to the millisecond, for the 'time' column."""
    t = time.time()
    return time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(t)) + f".{int(t % 1 * 1000):03d}"


def open_group(ip, port, interface):
    """Socket bound to (group, port) and joined on interface. Raises OSError on failure."""
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    if hasattr(socket, "SO_REUSEPORT"):
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
    # Binding to the group address (not 0.0.0.0) means this socket only gets that group's packets,
    # even where two groups share a port (e.g. 10831 is used by MTBT FO and CD Source 2).
    sock.bind((ip, port))
    mreq = struct.pack("4s4s", socket.inet_aton(ip), socket.inet_aton(interface))
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, mreq)
    sock.setblocking(False)
    return sock


def check_multicast(entries, interface, duration):
    stats = {}
    socks = {}
    for e in entries:
        stats[e] = {"packets": 0, "bytes": 0, "first": None, "error": ""}
        try:
            socks[open_group(e[3], e[4], interface)] = e
        except OSError as ex:
            stats[e]["error"] = f"join failed: {ex.strerror or ex}"

    print(f"Listening on {len(socks)} multicast groups for {duration} s ...", flush=True)
    end = time.monotonic() + duration
    while socks and time.monotonic() < end:
        ready, _, _ = select.select(list(socks), [], [], min(0.5, max(0.0, end - time.monotonic())))
        for s in ready:
            e = socks[s]
            while True:
                try:
                    data = s.recv(65535)
                except BlockingIOError:
                    break
                except OSError as ex:
                    stats[e]["error"] = f"recv: {ex.strerror or ex}"
                    break
                st = stats[e]
                st["packets"] += 1
                st["bytes"] += len(data)
                if st["first"] is None:
                    st["first"] = time.monotonic() - (end - duration)
    for s in socks:
        s.close()
    logged = now()

    rows = []
    for e in entries:
        st = stats[e]
        if st["error"]:
            status = "ERROR"
        elif st["packets"] == 0:
            status = "NO DATA"
        else:
            status = "OK"
        rows.append({
            "time": logged, "group": e[0], "name": f"{e[1]} [{e[2]}]", "ip": e[3], "port": e[4], "status": status,
            "packets": st["packets"],
            "rate": f"{st['bytes'] * 8 / duration / 1e6:.2f} Mbps" if st["packets"] else "",
            "detail": st["error"] or (f"first packet after {st['first']:.2f} s" if st["first"] is not None else ""),
        })
    return rows


def check_tcp_one(entry, timeout, source_ip):
    group, name, ip, port = entry
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(timeout)
    t0 = time.monotonic()
    try:
        if source_ip:
            sock.bind((source_ip, 0))
        sock.connect((ip, port))
        status, detail = "OK", f"connected in {(time.monotonic() - t0) * 1000:.0f} ms"
    except socket.timeout:
        status, detail = "TIMEOUT", f"no answer within {timeout} s (filtered / route / server busy)"
    except ConnectionRefusedError:
        status, detail = "REFUSED", "host reachable, nothing listening on the port"
    except OSError as ex:
        status, detail = "ERROR", ex.strerror or str(ex)
    finally:
        sock.close()
    return {"time": now(), "group": group, "name": name, "ip": ip, "port": port, "status": status, "packets": "",
            "rate": "", "detail": detail}


def check_tcp(entries, timeout, source_ip):
    with ThreadPoolExecutor(max_workers=len(entries) or 1) as pool:
        return list(pool.map(lambda e: check_tcp_one(e, timeout, source_ip), entries))


# ----------------------------------------------------------------------------------------------------
def print_table(rows):
    cols = ["time", "group", "name", "ip", "port", "status", "packets", "rate", "detail"]
    widths = {c: max(len(c), *(len(str(r[c])) for r in rows)) for c in cols}
    line = "  ".join(c.upper().ljust(widths[c]) for c in cols)
    print(line)
    print("-" * len(line))
    for r in rows:
        print("  ".join(str(r[c]).ljust(widths[c]) for c in cols))


def main():
    groups = sorted({e[0] for e in MULTICAST} | {e[0] for e in TCP})
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--interface", required=True,
                    help="local IP of the exchange-facing NIC, used to join multicast groups (e.g. 10.234.31.134)")
    ap.add_argument("--tcp-source", default="",
                    help="local IP to make TCP connections from (default: chosen by the routing table)")
    ap.add_argument("--duration", type=float, default=10.0, help="seconds to listen on multicast (default 10)")
    ap.add_argument("--tcp-timeout", type=float, default=10.0, help="TCP connect timeout in seconds (default 10)")
    ap.add_argument("--only", action="append", default=[],
                    help=f"check only these groups (repeatable, prefix match). Groups: {', '.join(groups)}")
    ap.add_argument("--no-multicast", action="store_true", help="skip multicast checks")
    ap.add_argument("--no-tcp", action="store_true", help="skip TCP checks")
    ap.add_argument("--csv", help="also write the results to this CSV file")
    args = ap.parse_args()

    def wanted(group):
        return not args.only or any(group.upper().startswith(o.upper()) for o in args.only)

    mc = [e for e in MULTICAST if wanted(e[0])] if not args.no_multicast else []
    tcp = [e for e in TCP if wanted(e[0])] if not args.no_tcp else []
    if not mc and not tcp:
        sys.exit("Nothing to check (check --only / --no-* options).")

    rows = []
    if tcp:
        print(f"Testing {len(tcp)} TCP endpoints ...", flush=True)
        rows += check_tcp(tcp, args.tcp_timeout, args.tcp_source)
    if mc:
        rows = check_multicast(mc, args.interface, args.duration) + rows

    print()
    print_table(rows)

    bad = [r for r in rows if r["status"] != "OK"]
    print(f"\n{len(rows) - len(bad)} OK, {len(bad)} not OK, out of {len(rows)} endpoints.")
    if any(r["status"] == "NO DATA" for r in bad):
        print("NO DATA hints: feed not subscribed/enabled by the exchange for this member, outside market hours,\n"
              "wrong --interface, IGMP join not reaching the switch, rp_filter dropping packets\n"
              "(sysctl net.ipv4.conf.<nic>.rp_filter=0 or 2), or a firewall (iptables/nft) on UDP.")

    if args.csv:
        with open(args.csv, "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
            w.writeheader()
            w.writerows(rows)
        print(f"Results written to {args.csv}")

    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
