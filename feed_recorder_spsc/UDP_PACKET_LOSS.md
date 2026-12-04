# Where UDP packets get lost when `kernel_drops` is 0

The recorder's stats line has a `kernel_drops` counter. It is easy to read it as "packets the machine lost",
but it counts **only one kind of loss**: the stream's UDP socket receive buffer overflowing.

The receiver enables `SO_RXQ_OVFL` on each socket (`src/Timestamping.cpp`). The kernel then reports with
every packet how many packets it has discarded so far because that socket's buffer was full, and
`src/UDPReceiver.cpp` adds the difference to `kernel_drops`.

A packet passes through many earlier stages before it reaches the socket buffer. If it is lost at any of
them, the socket never sees it, so the missinglog shows a gap while `kernel_drops` stays 0.

## The path of one multicast packet

```
 NSE matching engine
   │ ① exchange-side drop (NSE: "occasional drops ... is an expected behaviour")
   ▼
 Exchange network / leased line / our switches
   │ ② network drop: congestion, microbursts, IGMP snooping problems
   ▼
 NIC hardware: RX ring buffer
   │ ③ NIC drop: ring full because the CPU did not empty it fast enough
   ▼
 Driver / softirq (NAPI) → per-CPU backlog queue
   │ ④ backlog drop: net.core.netdev_max_backlog exceeded
   ▼
 IP layer: rp_filter, iptables/nftables, checksum
   │ ⑤ packet filtered out or bad
   ▼
 UDP socket receive buffer (socket_rcvbuf_bytes, 64 MB)
   │ ⑥ socket buffer overflow  ← the ONLY stage kernel_drops counts
   ▼
 recvmmsg() → SPSC queue
   │ ⑦ queue full (writer too slow) → q_drops
   ▼
 Writer → data file; a missing sequence → missinglog CSV
```

| Stage | Counted by the recorder? | Where to look |
|---|---|---|
| ① Exchange | no | compare Source 1 and Source 2 missinglogs |
| ② Network / switch | no | switch port counters |
| ③ NIC ring | no | `ethtool -S <nic>` |
| ④ Softirq backlog | no | `/proc/net/softnet_stat` |
| ⑤ IP filtering | no | `sysctl ... rp_filter`, `nstat`, firewall rules |
| ⑥ Socket buffer | **yes**, `kernel_drops` | `nstat -az \| grep UdpRcvbufErrors` |
| ⑦ SPSC queue | **yes**, `q_drops` | recorder stats line |

## Each stage in detail

### ① Exchange side

The NSE circular (NSE/MSD/74019, Annexure 3 B) says it directly: *"MTBT data broadcast being on UDP, there
can be occasional drops in the broadcasts provided by the Exchange ... It is an expected behaviour."*

NSE sends the same sequence numbers on Source 1 and Source 2 (the delayed feed). Record both
(`config.json` and `secondary_config.json`) and compare the missinglogs:

- **The same sequence numbers missing on both sources:** the packet almost certainly never left the
  exchange, or was lost before our network. Nothing on our server can fix that; only TCP recovery fills it.
- **Different sequences missing on each source:** the loss is on our side (②, ③ or ④).

### ② Network and switches

- **Microbursts.** An FO MTBT stream averages up to about 40 Mbps, but around market open it can briefly
  arrive at line rate for microseconds. A switch port buffer can overflow even though the average looks
  low. Check the switch interface counters for output drops or discards on the port facing the server.
- **IGMP snooping without a querier.** The switch forgets our multicast membership after a few minutes and
  stops forwarding the group. This shows up as **large** gaps, often at regular intervals, rather than
  single missing packets.

### ③ NIC ring buffer

This is the most common place for loss when `kernel_drops` is 0. The NIC copies each packet into a ring of
receive buffers in memory. If the CPU does not empty the ring quickly enough, for example during a burst or
when the core handling the NIC's interrupts is busy, the NIC has nowhere to put new packets and drops them
in hardware.

```bash
ethtool -S <nic> | grep -iE "drop|miss|discard|no_buf|over|fifo|err"
ethtool -g <nic>                 # current and maximum RX ring size
cat /proc/interrupts | grep <nic> # which cores handle the NIC's interrupts
```

- Counter names depend on the driver: `rx_missed_errors`, `rx_no_buffer_count`, `rx_fifo_errors`,
  `rx_dropped`, `rx_out_of_buffer` and similar. If they go up during market hours, this is the stage.
- Fix: a bigger ring (`ethtool -G <nic> rx 4096`, or the maximum `ethtool -g` shows).
- Keep the NIC's interrupts off the busy-polling receiver cores. With the current config, core 0 is
  stream 1's receiver, and core 0 also does much of the kernel's own work.

### ④ Softirq backlog

After the NIC, the kernel processes packets in a softirq and queues them per CPU.

```bash
cat /proc/net/softnet_stat   # one line per CPU, values in hex
                             # column 2 = dropped, column 3 = time_squeeze
```

- Column 2 above 0: raise `net.core.netdev_max_backlog` (for example to 10000–250000).
- Column 3 going up: softirq ran out of time per run. Consider raising `net.core.netdev_budget`.

### ⑤ IP layer filtering

```bash
sysctl net.ipv4.conf.all.rp_filter net.ipv4.conf.<nic>.rp_filter   # must be 0 or 2 for multicast
nstat -az | grep -iE "InDiscards|InHdrErrors|InCsumErrors"
iptables -L -v -n ; nft list ruleset
```

With strict `rp_filter=1` the kernel drops multicast whose source address is not routable back through the
same NIC. That usually drops a whole feed rather than single packets.

### ⑥ Socket receive buffer (`kernel_drops`)

The only stage `kernel_drops` measures. `nstat -az | grep -iE "UdpRcvbufErrors|UdpInErrors"` shows the same
thing system-wide. If it stays 0, the 64 MB `socket_rcvbuf_bytes` and the busy-polling receivers are keeping
up.

### ⑦ SPSC queue (`q_drops`)

If the writer thread falls behind and the ring between receiver and writer is full, the receiver drops the
packet and counts it in `q_drops`. If this is 0 too, the application is not losing anything.

## Narrowing it down

1. **`q_drops` and `kernel_drops` both 0:** the recorder itself is not losing packets. Look earlier.
2. **`ethtool -S <nic>`** before and after market hours, and compare. This catches ③, the most likely cause.
3. **`/proc/net/softnet_stat`** for ④.
4. **Compare the Source 1 and Source 2 missinglogs.**
   - The same sequences missing on both: exchange side or upstream (① or ② before our switch).
   - Different sequences on each: our side (② at our switch, ③ or ④).
5. **Switch port counters** for ②.

For 40 Mbps FO streams with `kernel_drops` 0, the usual answer is either **③ the NIC ring overflowing during
market-open microbursts** or **① ordinary exchange-side UDP loss**. Comparing the two sources tells you which.
