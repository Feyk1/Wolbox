# Testing — strategy and responsibilities

> This document answers one specific question: **what is tested, how, where and
> who runs it**. It is not a wish list; every row has a command or a reason why it
> is manual.

## 1. Principles

1. **Logic is tested without a board.** `core` does not include ESP-IDF and runs on
   the host.
2. **Hardware is tested with hardware.** QEMU does not emulate WiFi; it does not
   replace the board for AP, STA or WoL.
3. **The system is tested end to end.** One real wake is worth more than ten
   mocks.
4. **Failures are tested too.** Invalid MAC, revoked token and no network are
   covered.
5. **Evidence is recorded.** Command + result, not "it passes".
6. **The manual is justified.** If it can be automated without hardware, it is
   automated.

## 2. Levels

| Level | What it tests | Where it runs | Speed |
| :--- | :--- | :--- | :--- |
| **L0 Static** | Format, lint, types, warnings, links | Host/CI | Seconds |
| **L1 Host unit** | Pure `core` logic | Host (CMake + CTest) | Milliseconds |
| **L2 Contract** | HTTP API, WS, NVS schema, TS types | Host/CI | Seconds |
| **L3 HIL** | Real firmware on the board, NVS, HTTP, AP | Board + host | Minutes |
| **L4 LAN system** | Browser/Telegram → ESP32 → PC | Real LAN | Minutes |
| **L5 Remote** | Browser → Worker → ESP32 → PC | WAN + Worker | Minutes |
| **L6 Soak** | 7 days, heap, RSSI, reconnections | Board + host | Days |
| **L7 Security** | Auth, rate limit, dump | Host + board | Minutes |

## 3. Matrix by component

| Component | Automatable | Needs hardware/person |
| :--- | :--- | :--- |
| `core` (MAC, WoL, parsers, states, config) | L1: host unit tests, vectors, parser fuzz | Nothing |
| `platform` (storage, time, reset, RNG) | L1 with fakes; L3 with the ESP implementation | Board for the real adapter |
| `config_service` | L1 for serialization/CRC/slots; L3 for real NVS and self-test | Board + flash dump |
| `wifi_mgr` / `provisioning` | L3 partial: AP/STA, portal, PoP | Phone or WiFi dongle |
| `api_server` | L1 for handlers; L3 for the real API | Board on the LAN |
| `wol_service` | L1 for the packet; L3 UDP capture | Board + target PC |
| `scan_service` | L1 with a simulated ARP table; L3 on the LAN | Board + real network |
| `transport_telegram` | L2 mock Bot API; L4 real bot | Token + human message |
| `transport_worker` | L2 fake device + local WSS; L5 with the real Worker | Cloudflare account + board |
| `worker` | L2 Vitest for protocol, session and transports; manual fake device | Token to deploy |
| `ui` | L2 Vitest for formatting/i18n; visual review | Human review |
| Target PC | L3 with `wol_probe.py` and ping | BIOS/driver + shutdown/suspend |
| Full system | L4/L5 with all channels | Accounts + hardware |

## 4. Environments and prerequisites

| Environment | Needs | Current status |
| :--- | :--- | :--- |
| Host tests | CMake, GCC/Clang, Python 3 | Available |
| Firmware | Docker + `espressif/idf` image | Docker and 5.4.1 image available |
| HIL | Board over USB, `dialout` permissions, Python | ESP32-D0WD-V3 4 MB; provisioning, API and UI on the LAN; HTTP smoke 4/4 |
| Worker | Node 22 + `npm ci` + Wrangler | 11 tests, `tsc` OK and deployed |
| UI | Node 22 + `npm ci` + Vitest | 7 tests, `svelte-check` and build OK |
| Telegram | Bot token + one human chat | A test bot configured and online |
| Cloudflare | Account + API token/OAuth | Worker deployed |
| Target PC | WoL in BIOS/driver + access to shut down/suspend | Validated end-to-end on 2026-12-03 via LAN, Worker and Telegram in Automatic mode; the test NIC ignored broadcast-only. The second PC lacks WoL support. |

## 5. L1 — Host unit

- `firmware/components/core` builds without ESP-IDF.
- Framework: CTest + a minimal harness (`firmware/test/host/test_util.h`), with no
  external dependencies.
- Mandatory cases:
  - WoL: 102 bytes, 6×`FF`, 16×MAC, invalid MAC.
  - WoL on the wire: `tools/wol_listen.py` on another host receives 102 bytes, 6×`FF` and
    16×MAC; test unicast and broadcast.
  - MAC: parsing, format, uppercase/lowercase, length.
  - Config: serialization, CRC, slots, rollback, schema.
  - Parsers: Telegram commands, API JSON, WS messages, limits.
  - States: boot/recovery, transport, backoff.
  - Security: token comparison and allowlist.
- Command: `./scripts/test-host.sh`.

## 6. L2 — Contract

- `docs/design/protocol.md` is the source; firmware, Worker and UI must follow the
  same schema.
- Live smoke: `./scripts/test-contract.sh` checks the board's JSON shapes and the
  `401` auth error. It needs `WOLBOX_API_KEY` or `WOLBOX_API_KEY_FILE`.
- There is no separate OpenAPI/schema file yet; add one when the contract changes.
- Rules: `v: 1`, `id` mandatory on commands, errors with a stable `code`.

## 7. L3 — HIL (hardware-in-the-loop)

- Tests:
  - Flash and boot; log of chip, flash, PSRAM and MAC.
  - NVS: write/read/reboot and self-test.
  - HTTP: `/status`, `/caps`, `/devices`, `/wol` against the board.
  - AP: portal and PoP with a WiFi client (phone or dongle).
  - Recovery: 3 quick resets; config intact.
  - WoL: packet capture on the host; 3 modes.
- HTTP smoke: `./scripts/test-hil.sh` checks WiFi, heap, enabled channels and the
  static UI without serial access. It needs the LAN API key.
- Flashing, reset and the real wake remain manual. The HIL smoke is HTTP-based.

## 8. L4/L5 — System and remote

- **L4 LAN:** browser/Telegram → ESP32 → PC. It is manual/browser review today;
  shutting down or suspending the PC is manual.
- **L5 Worker:** browser → Worker → DO → ESP32; tested with the real ESP32.
- **Real Telegram:** the test bot replies; the mock covers 401/429/allowlist.

## 9. L6 — Soak

- `scripts/soak.sh` (detached) and `tools/soak.py` sample `/api/v1/status` every
  60 s: free heap, RSSI, uptime, reconnections, last wake.
- Duration: 7 days.
- Criterion: no leaks, no unexpected reboots, reconnection in <60 s.
- Status: completed and reviewed.

## 10. L7 — Security

- Auth: no token → 401; invalid token → 401; allowlist → ignored.
- Rate limit: N attempts → temporary block.
- Secrets: `esptool read_flash` + `strings` shows no tokens.
- Config: rollback and recovery AP.
- Logs: contain no tokens, passwords or sensitive payloads.
- Security review of the threat model and the cryptographic code.

## 11. Manual (justified)

| Test | Why it is manual |
| :--- | :--- |
| BIOS/driver WoL and shutting down/suspending the PC | There is no guaranteed physical/remote access |
| Creating the bot and Cloudflare account | Requires identity and ToS |
| Board silkscreen if the script does not conclude | Requires seeing the hardware |

## 12. Evidence and gate

Record the command and its result as evidence:

```text
command: ./scripts/test-host.sh
result: 11 tests passed
command: ./scripts/check.sh
result: GREEN (skips recorded)
```

Local gate (`./scripts/check.sh`):

- Git hygiene and secrets.
- Host tests.
- Documentation links.
- Markdownlint/YAML/shellcheck if installed; otherwise, **skip recorded**.
- Firmware/Worker/UI only if the toolchain and dependencies are present.

CI (`.github/workflows/ci.yml`):

- Docs + host tests always.
- Firmware matrix with Docker.
- Worker and UI with `npm ci` and their versioned lockfiles.
- Static: cppcheck, informative clang-tidy.

## 13. Current gaps

- The board builds, boots, provisions over 2.4 GHz, recovers with 3 resets,
  serves the API and UI, scans, sends WoL, operates Telegram and completes the
  relay. Wake-on-LAN is validated end-to-end via LAN, Worker and Telegram in
  Automatic mode; broadcast-only was not effective on the test NIC. The
  stability soak was completed and reviewed.
- Telegram and Cloudflare are configured; the tokens do not live in the repo.
- Contract and HIL smoke tests are automated against the board; flashing and
  reset remain manual. The real wake was validated manually from the LAN UI,
  Worker UI and Telegram.
