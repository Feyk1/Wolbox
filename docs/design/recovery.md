# Recovery and boot states

> There is no button. Recovery relies on three dirty boots, a non-destructive AP
> and a configuration rollback.

## 1. Boot state machine

```text
BOOT
 ├─ NVS unreadable or corrupt → FACTORY_DEFAULTS
 ├─ dirty=1 and count+1 >= 3 → AP_MODE (count=0)
 ├─ no WiFi configured → AP_MODE
 └─ normal → NORMAL
```

- `NORMAL`: STA + channels + UI.
- `AP_MODE`: AP + portal, without erasing the config.
- `FACTORY_DEFAULTS`: default values; only if NVS cannot be read.
- `RECOVERY`: manual entry via authenticated API or a configured pin.

## 2. Dirty boot counter

Keys `boot_dirty` (u8) and `boot_count` (u8) in the `wolbox` NVS.

```text
init:
  if dirty == 1: count++
  else: count = 1          # the current boot counts as dirty
  dirty = 1
  if count >= 3: count = 0; ap_mode = true

after 30 s:
  dirty = 0
  count = 0

clean_reboot():
  dirty = 0; count = 0
  esp_restart()
```

- A power cut after hours of service does not count.
- Three quick unplugs do count.
- A boot loop due to a bug counts.
- A restart via API clears `dirty` before restarting.

## 3. Non-destructive AP

- The AP opens with the current configuration intact.
- It is only replaced when a new one is confirmed (PoP + STA + watchdog).
- If the 10-minute window expires, it restarts with the previous one.

## 4. Configuration watchdog

When applying a change:

1. Write to the inactive slot.
2. Apply.
3. Wait for the rescue channel to be online (or for the local API to respond).
4. Confirm the slot.
5. If it does not confirm within N minutes, revert and restart.

N minutes: initial value 3; tuned during tests so as not to keep the user waiting
too long.

## 5. Clean restart

- `POST /api/v1/reboot` and Telegram `/reboot`.
- Clears `dirty` before `esp_restart()`.
- Does not count toward the three boots.
- Does not erase configuration.

## 6. Tests

| Test | Level | Criterion |
| :--- | :--- | :--- |
| 3 quick resets | HIL | AP active, config intact |
| Clean reset via API | HIL | Does not open AP |

## 7. Limits

- Without a button, the user must be able to do three quick restarts (unplug or
  reset). This is clearly documented.
- If the hardware does not allow a clean reset, a pin can be configured via Kconfig.
- The configuration rollback does not protect against a completely corrupt flash;
  USB flashing is for that.
