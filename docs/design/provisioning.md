# Provisioning and recovery

> Configure without a button or screen, and do not lose access if something fails.

## 1. First boot

1. Without WiFi credentials, the device brings up the `Wolbox-XXXX` AP and a
   captive portal.
2. The user connects and the app opens at `http://192.168.4.1`.
3. The SSID, password and an API key are sent, signed with PoP.
4. The device validates, saves, connects as STA and brings the AP down.

## 2. AP details

- **SSID:** `Wolbox-XXXX`, where `XXXX` are the last 4 of the MAC or a random
  persistent suffix. SSIDs are case-sensitive.
- **Window:** 10 minutes in production; 30 minutes on the bench
  (`CONFIG_WOLBOX_AP_WINDOW_MIN`). The release sets 10.
- **Security:** open AP + PoP on the API, the same approach as ESPHome.
- **Channel:** on confirmation, the AP may change because the STA dictates it. The
  response is sent before the change and the app tolerates the drop.
- **No button:** the AP opens on first boot and after three dirty boots.
- **Non-destructive:** the current configuration is not erased until the new one
  confirms. If the window expires, it restarts with the previous one.

## 3. PoP (Proof-of-Possession)

- The AP shows a short pairing code on the configuration screen. It authorizes
  this one-time setup session.
- The app sends it in `POST /api/v1/provision`; the device compares it in constant
  time.
- Attempt limit and temporary lockout.
- Without a valid PoP, nothing is saved.

### 3.1 API key at setup

- The API key field is optional. It is the bearer key for the local dashboard and
  the LAN API.
- Leave it empty to let the board generate one. The portal shows it once after a
  successful setup, with a copy button.
- To use your own, provide 64 hex characters, for example from
  `openssl rand -hex 32`. The board stores a hash and never returns it.

### 3.2 After the AP closes

The setup portal only configures WiFi and the API key. When it closes, connect
the phone or computer to the same WiFi and open `http://<board-ip>/` (or
`http://wolbox.local/`). Telegram and Worker are configured in **Channels**.
The remote Worker UI is read-only for channels; editing happens on the LAN.

> The open AP is an accepted trade-off: the window is short and the configuration
> is not applied without PoP. A neighbor present at first boot could try; it is
> documented as residual risk.

## 4. Configuration commit

1. Validate SSID/pass and PoP.
2. Write to the inactive slot (`cfg`) with CRC and `seq`.
3. Apply and start an N-minute watchdog.
4. If the STA gets an IP and the rescue channel (Telegram or local API) responds,
   confirm the slot.
5. If not, revert to the previous slot and restart.

**Rule:** a change cannot leave both Telegram and the rest without a channel at
the same time.

## 5. Recovery: the three dirty boots

In NVS, namespace `boot`: `dirty` (u8) and `count` (u8).

```text
on boot:
  if dirty == 1 → count++
  else          → count = 0
  dirty = 1
  if count >= 3 → count = 0; AP mode

after 30 s of operation:
  dirty = 0; count = 0

restart requested via API:
  dirty = 0; esp_restart()
```

The real rule: **a boot counts only if the previous one lasted less than 30
seconds.**

| Situation | Counts? | Why |
| :--- | :--- | :--- |
| Power cut after hours of service | No | The previous boot set `dirty=0` |
| Three quick unplugs | Yes | Each one boots with `dirty=1` |
| Boot loop due to a bug | Yes | It never reaches 30 s |
| Restart via API | No | `dirty` is cleared beforehand |
| First factory boot | No | `dirty` does not exist |

## 6. Non-destructive AP mode

- The current configuration is not erased.
- It is only replaced when a new one is confirmed.
- If the window expires, it restarts with the previous one.

## 7. Changing WiFi

- Only from the AP. Never via Telegram or the relay: a mistake leaves the device
  without a network.
- The local UI can request `POST /api/v1/pairing` (authenticated) to open the AP.
- The change is confirmed with the same transaction and watchdog.

## 8. Tests

- L3 HIL: 3 quick resets → AP; config intact.
- L3: clean reset via API → does not count.
- Manual: portal with a phone; WiFi change; AP expires and returns to the previous
  config.

## Guide

Screenshots and the step-by-step flow live in
[`docs/guides/setup-portal.md`](../guides/setup-portal.md).
