# Test Wake-on-LAN from a computer

> This is a host-side test. It does not use the board, the API key or the Worker.
> Use it to check the target PC, the NIC and the network before blaming Wolbox.

## When to use it

- The dashboard says the packet was sent, but the PC stays off.
- You want to check a new PC before saving it in Wolbox.
- You need to compare limited broadcast, directed broadcast and unicast.
- You suspect the NIC only wakes on one port or one destination.

## Requirements

- Python 3.10 or later on a computer on the same LAN as the target.
- The target MAC. It is shown in the dashboard under **Devices**.
- For unicast, the target IP: **Last IP** in Devices, or the router lease.
- The target connected by Ethernet; WoL over WiFi needs WoWLAN.

## 1. Check the packet without sending it

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 --dry-run
```

The output includes `packet: 102 bytes` and the packet in hexadecimal. A valid
magic packet is six `FF` bytes followed by 16 copies of the MAC.

## 2. Send the packet

### Limited broadcast

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01
```

This is the default: `--target 255.255.255.255`, UDP port 9.

### Directed broadcast

Use the broadcast address of the target subnet:

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 --target 192.168.1.255
```

This is often more reliable than the limited broadcast when the router or
switch filters `255.255.255.255`.

### Unicast

`--target` accepts a unicast IP. The script still builds the same magic packet;
only the destination changes:

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 --target 192.168.1.50
```

Some NICs only wake on unicast. If that is your case, use the PC's current IP
and keep a DHCP reservation so it does not change.

`--broadcast` is kept as an alias of `--target` for compatibility, but
`--target` is clearer.

### Repeat and port

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 \
  --target 192.168.1.50 --repeat 3 --interval 0.5

python3 tools/wol_probe.py --mac 02:00:00:00:00:01 \
  --target 192.168.1.50 --port 7
```

The default port is UDP 9. Some NICs expect UDP 7; try it if 9 does nothing.

## 3. Wait for the PC

`--ping-host` checks the host once after sending:

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 \
  --target 192.168.1.50 --ping-host 192.168.1.50
```

`--wait N` polls every two seconds and needs `--ping-host`:

```bash
python3 tools/wol_probe.py --mac 02:00:00:00:00:01 \
  --target 192.168.1.50 --ping-host 192.168.1.50 --wait 90
```

It exits `0` when the host answers, `1` on timeout and `2` on a usage error. A
firewall may block ICMP; if the PC is clearly awake but ping fails, check with
another method.

## 4. Options

| Option | Default | Meaning |
| :--- | :--- | :--- |
| `--mac MAC` | required | Target MAC. |
| `--target IP` | `255.255.255.255` | Destination: limited broadcast, directed broadcast or unicast. |
| `--broadcast IP` | alias | Old name for `--target`. |
| `--port N` | `9` | UDP port. Try `7` for NICs that expect it. |
| `--repeat N` | `1` | Number of packets to send. |
| `--interval S` | `0.2` | Seconds between repeated packets. |
| `--dry-run` | off | Print the packet and exit without sending. |
| `--ping-host IP` | none | Check reachability after sending. |
| `--wait S` | `0` | Poll `--ping-host` for up to S seconds. |

## 5. Interpret the result

| Result | What it means |
| :--- | :--- |
| Packet sent and the PC wakes | The host, NIC and network are fine. If Wolbox fails, check the board mode and its `last_ip`. |
| Packet sent but the PC stays off | The problem is the PC/NIC/BIOS: enable **Wake on Magic Packet** and **Shutdown Wake-On-Lan**, disable EEE/Green Ethernet, check ErP/EuP, and try unicast or UDP/7. |
| Error sending | Wrong MAC, no route to the destination, or the interface is down. Try another host on the same subnet. |
| Ping never answers | Check the IP, the firewall and whether the PC really woke. |

If the host test works but the board does not, compare the board's mode with the
mode that worked here. A NIC that ignores broadcast-only packets needs
**Unicast** and a known `last_ip`.

## 6. Check the packet on another host

`tools/wol_listen.py` receives and validates a real packet:

```bash
python3 tools/wol_listen.py --port 9 --mac 02:00:00:00:00:01 --timeout 30
```

It prints the length, the hex payload and whether it found six `FF` bytes and 16
MAC repetitions. It does not wake anything.

## Related

- [Dashboard guide](dashboard.md)
- [Windows wake setup](windows-wol.md)
- [WoL design](../design/wol.md)
- [Wake modes](dashboard.md#wake-modes)
- [Recover the configuration AP](../runbooks/recover-ap.md)
