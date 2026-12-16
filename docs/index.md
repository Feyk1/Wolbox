# Wolbox

Wolbox is a bridge between the Internet and the home LAN to wake machines with
Wake-on-LAN and Wake-on-WLAN. The ESP32 lives on the local network, receives
commands via Telegram or its own Worker and emits the magic packet without
opening ports.

## Status

- Version 1.0.0: 4 MB ESP32 firmware with encrypted configuration, AP
  provisioning, recovery, API, scanning, local UI, WoL, Telegram and Worker.
- Worker deployed on Cloudflare.
- Wake-on-LAN validated end-to-end from the LAN UI, Worker UI and Telegram in
  Automatic mode; the test NIC ignored broadcast-only packets. The stability
  soak was completed and reviewed: no heap leak and WiFi stable.
- Firmware updates are done over USB.

## Getting started

- [Problem and scope](00-project-brief.md)
- [Setup portal](guides/setup-portal.md)
- [Dashboard](guides/dashboard.md)
- [Telegram bot](guides/telegram-bot.md)
- [Cloudflare Worker](guides/worker.md)
- [Windows wake setup](guides/windows-wol.md)
- [Wake test](guides/wol-test.md)
- [Architecture](01-architecture.md)
- [Testing](testing.md)
- [Threat model](threat-model.md)
- [Architecture decisions](adr/README.md)

## Operation

- [Flash](runbooks/flash.md)
- [Recover the AP](runbooks/recover-ap.md)
- [Rotate secrets](runbooks/rotate-secrets.md)
- [Deploy the Worker](runbooks/deploy-worker.md)
- [Release](runbooks/release.md)
