# Runbook — release

> A release is not published or tagged without explicit confirmation. This
> document lists the checks.

## 1. Release scope

- Version decided (SemVer) and recorded in `CHANGELOG.md`.
- Must items reviewed; pending Should items are declared.
  - **Note:** the test NIC ignored broadcast-only; Automatic works when the
    device has a known IP. Record the mode for each target and verify it again
    after a DHCP or hardware change.
- Known limitations published:
  - Wake-on-LAN validated end-to-end from the LAN UI, Worker UI and Telegram in
    Automatic mode; the test NIC ignored broadcast-only. WoWLAN from S0ix
    remains limited by the NIC.

## 2. Local gate

- `./scripts/check.sh` green; skips recorded.
- `./scripts/test-host.sh` (11 tests).
- `cd worker && npm test && npm run typecheck` (11 tests).
- `cd ui && npm test && npm run check && npm run build` (7 tests).
- `npx markdownlint-cli2 ...` without errors.
- Firmware built for the declared target/flash.
- UI included in `storage.bin` and `worker/public`.

## 3. Minimum HIL

- Boot, saved WiFi, IP and API.
- Telegram `/status` and `/devices`.
- Worker: remote UI, session, status and wake.
- ARP scan.
- Three resets → non-destructive AP.
- Clean restart and preserved configuration.

## 4. Security and secrets

- `git status` clean; no `.env`, tokens or artifacts.
- `strings` of the binary and the NVS dump without API key, tokens or PEM keys.
- Logs without tokens; the Telegram token does not appear.
- Worker secrets set with `wrangler secret put`.
- Rotation documented in `docs/runbooks/rotate-secrets.md`.

## 5. Artifacts

- Merged image and `storage.bin` with published SHA-256 hash.
- Worker with version/deployment ID recorded.
- `checkpoint-*` tag or signed release only after confirmation.

## 6. Rollback

- Previous firmware available over USB.
- Worker: `wrangler rollback` or previous deployment.
- Config: dual slot; AP via three boots.
- If a token is rotated, the board is reconfigured via AP or Telegram.

## 7. Soak

> The 7-day soak is a release confidence gate, not a prerequisite for deploying
> a test build. Manual tests and reboots restart the window; record the new
> start.

- `scripts/soak.sh start` with the board on the LAN.
- 7 days without restarts, stable heap and channels online.
- Review `~/.wolbox/soak.csv` and the serial logs.
- An expected network failure does not count as a restart; an unexpected one
  does.

## 8. Close-out

- Evidence and lessons recorded.
- `CHANGELOG.md` updated.
- README and public limits updated.
- ADR if a decision changed.
- Brief retrospective.
