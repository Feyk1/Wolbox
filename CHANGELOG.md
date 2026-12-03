# Changelog

All notable changes to this project are documented here.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

Nothing yet.

## [1.0.0] - 2026-12-03

### Added

- Bring-up of the 4 MB ESP32-D0WD-V3 board and flash.
- Persistent configuration with dual slot and CRC, AES-256-GCM secrets, API key
  with salt+hash, PoP and rate limit.
- Provisioning AP with captive portal, 2.4 GHz network scan and STA connection.
- Recovery via three dirty boots with a non-destructive AP.
- Authenticated HTTP API with Bearer: status, capabilities, device CRUD, scan,
  channels, pairing and clean reboot.
- ARP scan of the LAN with approximate OUI and `last_ip` update for saved
  devices.
- Local UI in LittleFS with five screens, bilingual English/Spanish, an API
  key gate, device selection and saving of scan results.
- WoL with a 102-byte magic packet, limited/directed broadcast, unicast and
  batch of one, several or all devices; `last_wake` in the status.
- Telegram with long polling, per-chat allowlist, status/devices/scan/wake/reboot
  commands and pairing from the API.
- Worker relay with browser session, device WebSocket and
  `wake`/`status`/`devices`/`reboot` commands in a Durable Object.
- ESP32 WebSocket client, Worker configuration and shared remote UI;
  relay tested locally and deployed on Cloudflare.
- On-board config/crypto self-test and flashing that preserves NVS.
- Contract and HIL smoke tests for the live board, plus a tool-secret test in the
  gate.
- mDNS advertisement of `wolbox.local` and immediate Telegram/Worker start after
  provisioning closes.

### Changed

- Version 1.0.0 across firmware, dashboard and Worker.
- Dashboard refined for the 1.0.0 release: neutral surface layers, tighter type
  scale, hover and focus states, tinted notices, themed selection and
  scrollbars, a balanced 2x2 status grid, localized timestamps and clearer wake
  copy.
- Setup guides for Telegram and Cloudflare, with inline help in the channels and
  pairing cards.
- Deploy and Telegram tools prompt for missing API keys instead of requiring a
  file; prompted secrets are not written to disk.
- Dashboard and setup portal are bilingual with English default (PDR-010); the
  portal explains PoP and the API key and offers copy and download.
- Form controls share the same height, radius and spacing in the dashboard and
  portal.

### Deprecated

- Nothing yet.

### Removed

- Empty contract, system, soak and fixture test placeholders.

### Fixed

- Relay mode no longer shows channel/device editing forms; disabling a channel
  asks for confirmation; control borders meet 3:1; the document language follows
  the selected locale; relay copy and labels match the remote context.
- The relay reports the channel state sent by the device instead of a fixed
  value, hides the device fields it does not receive, and omits the WiFi signal
  when the device does not send it.
- The device delete button lines up with the mode selector.
- Checkboxes no longer inherit the control height, so their labels and marks
  line up in the toolbars.

### Security

- Nothing yet.

## [0.1.0] - 2026-12-01

### Added

- Initial project structure: ESP-IDF firmware, Worker, UI, tools, tests and
  planning documentation.
- Brief, architecture, plan, testing, threat model, ADRs, PDRs, design and runbooks.
- `core` skeleton with host-testable utilities and local gate.
- Initial CI and build/test/gate scripts.
- Internal provenance note, excluded from public documentation.

### Security

- Model without eFuse and with documented write-only secrets.
- Security limits and initial threat model.
