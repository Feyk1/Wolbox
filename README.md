# Wolbox

> An always-on bridge between the Internet and the local network to wake machines
> with Wake-on-LAN and Wake-on-WLAN.

**Documentation:** <https://feyk1.github.io/Wolbox/>

**Status:** Version 1.0.0. 4 MB ESP32 with config/secrets, provisioning,
recovery, API, scanning, local UI, WoL, Telegram and a deployed Worker.
Wake-on-LAN is validated end-to-end from the LAN UI, the Worker UI and Telegram
in Automatic mode. The test NIC ignored broadcast-only packets, so keep a known
IP for the unicast path. The stability soak was completed and reviewed: no heap
leak and WiFi stable. Firmware updates are done over USB.

## What it is

Wolbox is a low-power ESP32 that lives on the LAN, receives a command from outside
through an **outbound** channel (Telegram or its own Worker) and emits the magic
packet that wakes the sleeping machine. It opens no ports, does not depend on a
fixed IP and is configured without a button or a screen.

```mermaid
flowchart LR
    Phone[Phone / browser] -->|HTTPS| Worker[Cloudflare Worker<br/>+ Durable Object]
    Phone -->|Telegram app| Telegram[Telegram Bot API]
    Phone -->|LAN HTTP| Device[Wolbox ESP32]
    Worker -->|Outbound WSS| Device
    Device -->|Outbound HTTPS long poll| Telegram
    Device -->|UDP 9 broadcast/unicast| Target[Sleeping machine]
```

## What it is not

- It is not a KVM or a remote desktop.
- It is not a multi-user product or a central service operated by the author.
- It does not control power.
- It runs on development boards.
- It does not promise resistance against a physical attacker with a programmer.

## Key decisions

| Topic | Decision |
| :--- | :--- |
| Hardware | ESP32 / S3 / C3 / C6 development boards |
| Channels | Telegram + user's Worker |
| Local transport | HTTP; TLS only at the edge |
| Security | Obfuscated secrets; Worker session with password |
| Recovery | Three dirty boots → non-destructive AP |
| UI | Svelte 5 + Vite; LittleFS on the ESP32 and assets in the Worker |
| Builds | One merged binary per target and flash size |
| License | MIT |

## Structure

```text
firmware/   ESP-IDF: pure core, platform HAL, services and host/target tests
worker/     Cloudflare Worker + Durable Object
ui/         Svelte 5 + Vite; builds to LittleFS and to the Worker
tools/      Board identification, WoL, mocks and HIL
tests/      Contract, system and soak
docs/       Brief, architecture, plan, design, ADRs, runbooks
scripts/    Local gate and builds
```

## Getting started

### Requirements

- Linux with Docker.
- Node 22 and Python 3.12 for the Worker, UI and tools.
- One ESP32 board over USB (for HIL; not for bootstrap).

### Host tests (no board)

```bash
./scripts/test-host.sh
```

### Local gate

```bash
./scripts/check.sh
```

### Firmware

```bash
./scripts/build-firmware.sh --target esp32 --flash 4
python3 tools/flash.py --port /dev/ttyUSB0 --target esp32 --flash 4
```

The reference board is a 4 MB ESP32-D0WD-V3. The other targets build, but no
binaries are published for untested hardware.

### Worker and UI

```bash
cd worker && npm ci && npm run dev
cd ui && npm ci && npm run dev
```

Deployment and secrets are covered in `docs/guides/worker.md` and
`docs/runbooks/deploy-worker.md`.

## Documentation

| Document | Purpose |
| :--- | :--- |
| [`docs/00-project-brief.md`](docs/00-project-brief.md) | Problem, scope and success |
| [`docs/01-architecture.md`](docs/01-architecture.md) | Components, flows and contracts |
| [`docs/testing.md`](docs/testing.md) | What is tested, how and by whom |
| [`docs/threat-model.md`](docs/threat-model.md) | Assets, actors and mitigations |
| [Public documentation site](https://feyk1.github.io/Wolbox/) | The rendered public docs |
| [`docs/guides/`](docs/guides/) | Setup portal, dashboard, Windows setup, wake test, Telegram and Worker |
| [`docs/design/`](docs/design/) | Hardware, provisioning, transports, WoL, UI, protocol |
| [`docs/adr/`](docs/adr/) | Architecture decisions |
| [`docs/runbooks/`](docs/runbooks/) | Flash, recover the AP, rotate secrets, deploy |
| [`docs/glossary.md`](docs/glossary.md) | Terms |

### Local site

```bash
python3 -m pip install -r requirements-docs.txt
./scripts/docs.sh start     # http://0.0.0.0:8000
./scripts/docs.sh build     # MkDocs --strict
```

The site is served on the development network.

## Security and limits

- Secrets are obfuscated, not protected by hardware.
- Local HTTP is not encrypted; confidentiality depends on WiFi.
- The Worker uses a password-protected session and cookie; there is no MFA.
- An attacker with physical access and time can extract secrets; they are revoked.
- The Worker belongs to the user; the project does not operate a central service.

Read [`docs/threat-model.md`](docs/threat-model.md) before trusting the system
in a non-home environment.

## License

MIT. See [`LICENSE`](LICENSE).
