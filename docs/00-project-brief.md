# 00 — Project brief

> Public scope. If something is not here, it is not part of v1.

## 1. Summary

Wolbox is an always-on bridge between the Internet and the local network. It
receives commands through an outbound channel and wakes sleeping machines with
Wake-on-LAN and Wake-on-WLAN, without opening ports or depending on a fixed IP.

## 2. Problem

- **Current situation:** waking a powered-off or suspended machine from outside the
  LAN requires opening a port, configuring static NAT, leaving a machine powered on
  or using a VPN.
- **Pain:** the magic packet is a broadcast and routers do not forward it (RFC
  2644); the machine does not answer ARP while asleep; opening ports adds attack
  surface; Wake-on-WLAN depends on the NIC and the AP.
- **Why now:** a low-power ESP32 costs less than leaving a PC powered on and does
  not require central infrastructure.

## 3. Primary user

A technical person with a home LAN and at least one machine that supports
Wake-on-LAN. They want to wake it from their phone, without opening ports, without
a fixed IP and without operating a server.

Success means that this user wakes a powered-off machine from outside the home and
sees the result.

## 4. Scope

| Priority | Item | Acceptance criterion |
| :--- | :--- | :--- |
| **Must** | Wake over Ethernet from S5 | The target machine boots from off with one command |
| **Must** | Wake one, several or all | The UI and API accept one device, a selection or `all` with a per-device result |
| **Must** | Configuration AP + captive portal + PoP | A phone configures WiFi and an API key in under 10 minutes |
| **Must** | Secret persistence without plaintext | `strings` on the flash dump shows no tokens |
| **Must** | Authenticated local HTTP API | Status, devices and wake routes with Bearer |
| **Must** | Telegram with allowlist | Only the authorized `chat_id` can wake devices |
| **Must** | Recovery via three dirty boots | Three quick reboots open the AP without erasing configuration |
| **Must** | Local UI in LittleFS | Status, devices, channels and system |
| **Must** | Reproducible builds per target and flash size | One merged `.bin` and one command per board |
| **Should** | ARP scan | IP/MAC/vendor list in 2–4 seconds |
| **Should** | Worker relay with Durable Object | Remote UI and wake through the Worker |
| **Should** | WoWLAN from S3 | The machine wakes from suspend if the NIC allows it |

## 5. Success criteria

| Metric | Target | How it is measured |
| :--- | :--- | :--- |
| Wake over Ethernet from S5 | Under 15 seconds from the command | Stopwatch and ping to the machine |
| Initial configuration | Under 10 minutes without a console | Manual test with a phone |
| Stability | 7 days without reboot or heap leak | Soak using `/api/v1/status` |
| Secrets in flash | No plaintext tokens | `esptool read_flash` and `strings` |
| Installation | One command after identifying the board | `flash.py` on a clean board |
| Recovery | AP after three quick reboots | HIL test with resets |

The minimal demonstration is: from a phone, wake a powered-off PC over Ethernet
and see the confirmation; then wake it again from Telegram.

## 6. Constraints

| Type | Value | Impact if it changes |
| :--- | :--- | :--- |
| Stack | ESP-IDF v5.x (C), Cloudflare Worker (TS), Svelte 5 + Vite | Changes the implementation and CI |
| Hardware | ESP32-D0WD-V3, 4 MB; target PC validated end-to-end (LAN, Worker, Telegram) | Other NICs need their own wake validation |
| Legal | MIT; compatible dependencies | Review licenses before publishing |
| External dependency | Telegram and Cloudflare | They may change or go down; Telegram is the rescue channel |

**Most dangerous assumption:** the target machine wakes over Ethernet from S5 with
the right BIOS and driver configuration. Validate it with a magic packet from
another host before blaming the firmware.

## 7. Risks

| ID | Risk | Probability | Impact | Mitigation |
| :--- | :--- | :--- | :--- | :--- |
| R1 | WoWLAN does not wake from S3 | High | Medium | Document requirements; test with the real laptop; rely on Ethernet if needed |
| R2 | Not enough memory | Medium | High | Keep the two implemented channels; move to S3 with PSRAM only if required |
| R3 | Telegram or Cloudflare changes | Medium | Medium | Channels are independent; Telegram is the rescue channel |
| R4 | Buttonless recovery fails | Low | High | Three boots and a non-destructive AP; HIL test |
| R6 | Config change leaves the device offline | Medium | High | Dual slot, rollback and watchdog; recovery AP |
| R7 | The target PC does not have WoL configured | High | Medium | `wol_probe.py` and a BIOS/driver checks list |
| R8 | Heap leak during long runs | Medium | Medium | Soak and heap metrics |

## 8. Out of scope

- It is not a KVM or a remote desktop.
- It is not a multi-user product or a service operated by the author.
- It does not control power.
- It does not replace a VPN for general traffic; it carries wake commands and
  configuration only.
- It does not promise resistance against a physical attacker with a programmer
  and time.

## 9. Definition of v1

v1 includes the Must and Should items above. At the time of writing, the
firmware, the local UI, the Worker relay, Telegram and the real wake are
implemented. The stability soak was completed and reviewed. Firmware updates
are performed over USB.

v1 is complete when the wake demonstration works end to end, the soak is clean,
the flash dump contains no plaintext tokens and the public documentation
describes the real system and its limits.
