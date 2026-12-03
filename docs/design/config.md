# Configuration, secrets and identity

> Configuration contract. Defines what is stored, how it is protected and how it is verified
> before implementing `config_service`, `auth` and `secret`.

## 1. Scope

- Persist non-secret settings in NVS with **dual slot + CRC**.
- Store secrets (WiFi, Telegram, Worker) in an **AES-256-GCM envelope** with one
  key per device.
- Derive a stable `device_id` from the MAC.
- Store a **hash + salt** of the API key, never the key in plain text.
- Implement PoP for the AP (used by provisioning).
- Basic rate limit for auth.
- The HTTP API and the portal are documented separately.

## 2. NVS

Namespace `wolbox`.

| Key | Content | Secret |
| :--- | :--- | :--- |
| `cfg_a` | configuration record A (128 B) | No |
| `cfg_b` | configuration record B (128 B) | No |
| `devkey` | device AES-256 key (32 B) | Yes, obfuscated |
| `wifi_pass` | envelope of the WiFi password | Yes |
| `tg_token` | envelope of the Telegram token | Yes |
| `cf_secret` | envelope of the Worker secret | Yes |

The names fit within the 15-character NVS limit.

## 3. Configuration record

128 fixed bytes, little-endian, no C padding.

| Offset | Field | Type | Notes |
| :--- | :--- | :--- | :--- |
| 0 | `magic` | u32 | `WOLB` (`0x574F4C42`) |
| 4 | `schema` | u16 | 1 |
| 6 | `flags` | u16 | reserved; 0 |
| 8 | `seq` | u32 | increments on every save |
| 12 | `device_id` | 20 B | `wolbox-<12 hex>` + NUL |
| 32 | `api_salt` | 16 B | random salt |
| 48 | `api_hash` | 32 B | SHA-256(salt ‖ key) |
| 80 | `wifi_ssid` | 33 B | NUL-terminated |
| 113 | `wifi_configured` | u8 | 0/1 |
| 114 | `channels_enabled` | u8 | bit0 Telegram, bit1 Worker, bits 2–7 reserved |
| 117 | `lang` | u8 | 0 ES, 1 EN |
| 118 | `reserved` | 6 B | 0 |
| 124 | `crc32` | u32 | CRC32 IEEE of bytes 0–123 |

Rules:

- A record is valid if `magic`, `schema` and `crc32` are correct.
- The valid record with the most recent `seq` is chosen, using wrap-safe
  comparison.
- If both are invalid, defaults are used and a new one is written.
- On save, the **inactive** slot is written and `seq` is incremented; NVS performs
  the commit. The previous slot remains as rollback.
- `device_id` is derived from the MAC; an arbitrary one from the client is not
  accepted.

## 4. Secret envelope

```text
[0]      version = 1
[1..12]  nonce (12 B)
[13..14] cipher_len (u16 LE, maximum 256)
[15..]   ciphertext
[..]     GCM tag (16 B)
```

- AES-256-GCM with the device `devkey`.
- Fixed AAD: `wolbox-secret-v1`.
- The nonce is generated with the chip RNG on every seal.
- The blob is stored as-is in NVS; it is not interpreted outside `secret`.
- If the tag does not validate, it is rejected and no plain text is returned.
- The `devkey` is generated on first boot and stored in NVS. It is obfuscation,
  not a hardware root of trust.

## 5. API key

- 32 random bytes; shown once in hexadecimal (64 characters).
- Stores `salt` (16 B) + `hash` (32 B) = SHA-256(salt ‖ key).
- The comparison is constant-time.
- `Authorization: Bearer <hex>` on the LAN API.
- The key is not stored in plain text and is not returned by the API.
- Rotation: a new one is generated, stored, and the previous one stops working.

## 6. Identity

- `device_id = "wolbox-" + 12 lowercase MAC hex digits`.
- It is stable as long as the MAC does not change.
- It is used in `/status`, in the Worker and in the logs.
- It is not a secret.

## 7. PoP

- 6-digit code generated when the AP opens.
- It lives only in RAM; it is not persisted.
- 5 attempts; after the fifth it is locked until the AP restarts.
- Constant-time comparison.
- It is shown in the AP UI and sent in `POST /api/v1/provision`.
- The AP window and the configuration commit are part of provisioning.

## 8. Rate limit

- Simple sliding window per token/IP.
- Initial value: 10 attempts per minute; configurable.
- When the limit is exceeded: `429 RATE_LIMITED`.
- State lives in RAM; a restart clears it.

## 9. Integration

- `core`: `auth`, `config`, `secret`, without ESP-IDF.
- `platform`: `crypto` (SHA-256 + AES-GCM) and `kv` (get/set/erase/commit).
- `platform_esp`: mbedTLS + NVS.
- `config_service`: orchestrates slots, `devkey`, API key and secrets.
- `main`: initializes NVS and `config_service`; logs `device_id` and state, never
  secrets.
- The API is documented in `protocol.md`; provisioning uses PoP.

## 10. Limits

- An attacker with physical access can extract the `devkey` and the secrets;
  credentials are revoked.
- The `devkey` is not hardware-protected.
- The API key hash cannot be reversed, but a weak key can; high entropy is
  required.
- The in-RAM rate limit does not survive a restart.

## 11. Tests

| Test | Level | Criterion |
| :--- | :--- | :--- |
| Device ID from MAC | Host | Format and stability |
| API key hash/verify | Host | Valid, invalid and constant-time |
| PoP | Host | 6 digits, 5 attempts, lockout |
| Rate limit | Host | Window and restart |
| Record: encode/decode | Host | Roundtrip and CRC |
| Slots: selection and wrap | Host | Most recent seq, corruption |
| Secret: seal/open | Host + HIL | Roundtrip, tamper and wrong key |
| Real NVS | HIL | Save, restart, read |
| `strings` over dump | HIL | No plain-text secrets |
