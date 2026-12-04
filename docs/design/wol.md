# Wake-on-LAN and Wake-on-WLAN

> The magic packet is simple; the hard part is the network, the BIOS and the NIC
> of the target machine. This document separates what Wolbox controls from what it
> does not.

## 1. Magic packet

- 6 `FF` bytes + 16 repetitions of the 6-byte MAC.
- Total: 102 bytes.
- UDP to port 9 (or 7).
- It can be sent to limited broadcast, directed broadcast or unicast.

```text
FF FF FF FF FF FF
MAC × 16
```

## 2. Target requirements

| Medium | What it needs | Reality |
| :--- | :--- | :--- |
| Ethernet | Standby voltage (Vaux), WoL in BIOS, driver | Reliable from S5 |
| WiFi (WoWLAN) | Associated NIC, current GTK, AP that does not evict it | Almost always only from S3 |

A single broadcast covers both if they are in the same broadcast domain. It is
broken by *client isolation*, separate VLANs and an AP that evicts sleeping
clients.

## 3. Send modes

`wol_service` tries, in order:

1. **Limited broadcast:** `255.255.255.255:9`.
2. **Directed broadcast:** the subnet broadcast address (e.g.
   `192.168.1.255`).
3. **Unicast:** to the last known IP of the machine, if it exists.

Each mode is sent at least once; the result is reported per mode. It does not
retry indefinitely: a wake is idempotent but must not flood the LAN.

Implemented: `wol_service` uses a UDP socket with `SO_BROADCAST` and
computes the directed broadcast from the STA's IP/mask. `auto` mode skips unicast
if there is no `last_ip`; `unicast` requires a known IP.

### 3.1 One, several or all

- **One:** name or MAC; keeps the simple `POST /api/v1/wol` response.
- **Several:** `targets` with 1–10 names; sent in order, and each target reports
  its modes and errors separately.
- **All:** `all=true`; equivalent to the full list of saved machines.
- One failure does not cancel the rest of the batch; the client shows the summary
  and lets you retry only the failed ones.
- Machines with the same MAC are not duplicated (the list already prevents it), so
  the same packet is never emitted twice in a batch.
- The UI offers per-machine checkboxes, "Wake selected" and "Wake all"; the latter
  asks for confirmation.
- Telegram accepts `/wol <name|mac>`, `/wol a,b` and `/wol all` with the same
  behavior.

## 4. Diagnostics

- Check ARP/ICMP before and after (if the machine is asleep, it does not respond).
- Measure the time until the machine responds to ping.
- Verify the packet capture on a LAN host.
- Distinguish:
  - MAC written incorrectly or unknown machine;
  - packet not emitted (firmware/network);
  - packet emitted but the machine does not wake (BIOS/driver/NIC).

[`tools/wol_probe.py`](../guides/wol-test.md) lets you send the packet from the
host before involving the ESP32. If the host cannot wake the machine, the
problem is not Wolbox.

`tools/wol_listen.py` listens on UDP/9 and validates the actual payload: 102
bytes, six `FF` and 16 repetitions of the MAC. It helps separate "not sent" from
"sent but the machine does not wake". In testing the packet from the ESP32 was
received on another host by unicast and broadcast. The S5 Ethernet wake was
validated on 2026-12-03 from the LAN UI, Worker UI and Telegram in Automatic
mode; the test NIC did not wake on broadcast-only. On the reference laptop,
WoWLAN from S0ix is limited by the MT7921 NIC; that is a separate limitation.

## 5. Target PC checks

### BIOS/UEFI

- Wake-on-LAN enabled (sometimes "Power On by PCI-E" or "Wake on Magic Packet").
- ErP/EuP disabled if it cuts standby power.
- Windows Fast Startup disabled (if applicable).
- The NIC has power in S5 (link light on with the PC off).
- After changing these options, fully power cycle the machine. Hibernate is S4,
  not S5, and does not prove that wake from S5 works.

### Windows

- Device Manager → NIC → Properties → Power Management:
  "Allow this device to wake the computer" and "Only a magic packet".
- `powercfg /devicequery wake_armed` shows the NIC.
- If WoWLAN: "Wake on Magic Packet" in the advanced options and the AP does
  not evict sleeping clients.
- Step by step, including `powercfg /a` and the S3/S4/S5 tests:
  [Wake a Windows PC](../guides/windows-wol.md).

### Linux

- `ethtool <iface>` shows `Supports Wake-on: g` and `Wake-on: g`.
- `ethtool -s <iface> wol g` persists (udev/NetworkManager).
- For WoWLAN: `iw phy` shows `WoWLAN` and it is enabled with
  `iw phy <phy> wowlan enable magic-packet`.

## 6. LAN scan

- ARP/ICMP sweep of the /24 from the ESP32 in 2–4 s.
- Returns IP, MAC and approximate vendor by OUI (short table; may be missing).
- It does not see sleeping machines: the MAC is still saved and manual entry is
  always available.
- Updates `last_ip` for saved machines whose MAC appears.
- Respects the rate limit and does not saturate the network; it can be cancelled.

## 7. Tests

| Test | Level | Criterion |
| :--- | :--- | :--- |
| 102-byte packet | L1 | Exactly 6×`FF` + 16×MAC |
| Invalid MAC | L1 | Error, no send |
| LAN capture | L3 | The packet appears in `tcpdump` |
| Ethernet wake S5 | L4 | The PC boots in <15 s |
| WiFi wake S3 | L4 | The laptop wakes if the NIC allows it |
| No response | L4 | Reported without infinite retry |

## 8. Limits

- Wolbox cannot fix a BIOS without WoL or a NIC without standby.
- WoWLAN is the most fragile link; it is documented as best-effort.
- Broadcast does not cross routers; the ESP32 must be on the same LAN as the
  machine.
- The scan does not discover sleeping machines.
