# Threat model

> A lightweight model, not a certification. It identifies assets, actors, surfaces
> and mitigations. It is reviewed at the end of each phase and before a release.

## 1. Scope

| Inside | Outside |
| :--- | :--- |
| Remote attacker who finds the bot or the Worker | Physical attacker with a programmer and time |
| Neighbor on the same WiFi | Router or ISP compromise |
| Leaked or revoked token | Secure hardware guarantees |
| Configuration that leaves the device offline | Attacks on Telegram/Cloudflare |

## 2. Assets

| Asset | Why it matters | Where it lives |
| :--- | :--- | :--- |
| Telegram token | Allows controlling the bot | Encrypted NVS; write-only |
| Device API key | Local and Worker control | Hash in NVS; the user holds the value |
| WiFi credentials | Access to the LAN | Encrypted NVS |
| Worker secrets | Authenticate the device and the remote session | Worker + NVS |
| Worker password | Access to the remote UI | Worker secret; signed cookie in the browser |
| Device/MAC list | Network privacy | NVS |
| Wake availability | Main function | Firmware + channels |

## 3. Actors

| Actor | Capability | Motivation |
| :--- | :--- | :--- |
| Remote attacker | Scans the Internet, probes bots/relays | Wake devices, pivoting, vandalism |
| Neighbor on the WiFi | Sees traffic if they know the PSK; may try the AP | Access to the config |
| Legitimate user | Has the phone, the bot and the API key | Use the system |
| Person with temporary physical access | Can press reset, perhaps open the case | Tamper or extract |
| Attacker with a programmer | Reads/writes flash, extracts secrets | Not mitigated |

## 4. Trust boundaries

```mermaid
flowchart LR
    Internet -->|HTTPS/WSS| Edge[Worker / Telegram]
    Edge -->|WSS/VPN| Device[ESP32]
    Browser[LAN Browser] -->|HTTP| Device
    Device -->|UDP broadcast| LAN[LAN]
    Attacker[Physical attacker] -.->|flash/UART| Device
```

- **Internet → edge:** TLS; the device does not accept incoming connections.
- **Edge → device:** outbound WSS or tunnel; device token.
- **LAN browser → device:** HTTP without TLS; Bearer; WiFi protects the link.
- **Device → LAN:** UDP broadcast; anyone on the LAN can see it.
- **Physical → device:** out of scope; documented.

## 5. Attack surfaces

| Surface | Risk | Mitigation |
| :--- | :--- | :--- |
| Configuration AP | Neighbor configures the device | 10-min window, PoP, closes on confirmation |
| Captive portal | CSRF/XSS in the app | Static UI, no third-party data, basic CSP |
| LAN HTTP API | API key theft, replay | Bearer, rate limit, constant-time comparison |
| Telegram | Anyone can message the bot | `chat_id` allowlist; write-only token; 401 |
| Worker | Unauthenticated requests | Device token, user session, rate limit |
| Worker login | Password brute force | Long password, HTTPS, Cloudflare; no own rate limit |
| Session cookie | Theft via XSS or network | `HttpOnly`, `SameSite=Strict`, `Secure` on HTTPS, 7 days |
| WebSocket | Command injection, token in logs | Token in a header, message validation, no query |
| NVS | Secret extraction | AES-256-GCM with a per-device key; obfuscation, not a root of trust |
| Logs/UART | Token leakage | Redaction; never log secrets |
| Physical reset | Loss of config | Non-destructive AP; three boots |
| Dependencies | CVE in ESP-IDF/npm | Pinned versions; audit before release |

## 6. Threats and mitigations

| # | Threat | Prob. | Impact | Mitigation | Residual |
| :--- | :--- | :--- | :--- | :--- | :--- |
| T1 | Someone finds the bot and sends `/wol` | Medium | Medium | Allowlist; ignores other chats | If the authorized chat is compromised, there is control |
| T2 | Neighbor joins the AP and configures their WiFi | Low | High | PoP + window + closure | If present during the initial window, they can try |
| T3 | API key theft by LAN sniffing | Low | Medium | WPA2/WPA3; rate limit; rotation | Local HTTP is not encrypted; a WiFi peer with the PSK could |
| T4 | Telegram token in logs | Low | High | Write-only, redaction, no payload logs | Whoever has physical access to the device can read it |
| T5 | Replay of a command | Medium | Low | Idempotency, `id`, rate limit, nonce if applicable | A repeated wake is not serious |
| T6 | NVS corruption | Low | Medium | Dual slot + CRC | AP after three boots |
| T7 | Config that leaves the device offline | Medium | High | Dual slot + rollback + watchdog | If rollback also fails, AP via resets |
| T8 | Resource exhaustion (DoS) | Low | Medium | Rate limit, timeouts, body limits | An attacker on the LAN can flood |
| T9 | Secret extraction with a programmer | Medium | High | Obfuscation | **Not mitigated**; accepted |
| T10 | Compromised dependency | Low | High | Pin + audit + lockfile | Supply-chain risk |
| T11 | Worker password brute force | Medium | High | Long password, HTTPS, Cloudflare edge | No own rate limit; the edge limits abuse |
| T12 | Session cookie theft | Low | High | HttpOnly, SameSite, Secure, expiration | A same-origin XSS could act as the user |
| T13 | Leaked device token | Low | High | Bearer in a header, sealed NVS, rotation | Whoever has it can impersonate the ESP32 |

## 7. Security decisions

- **Obfuscation, not hardware:** protection is obfuscation and revocation
  (ADR-002).
- **Write-only secrets:** the API never returns tokens.
- **AES-256-GCM in NVS:** flash shows no plaintext; the key lives on the
  device (no hardware root of trust).
- **Bearer + PoP:** the local API uses a token; the AP uses proof-of-possession.
- **Deferred ECIES:** there is no WebCrypto on local HTTP (ADR-006).

## 8. Known limits

- An attacker with physical access and time can extract tokens; the damage is limited
  by revoking the bot, rotating the API key and changing the WiFi.
- Local HTTP is not encrypted; confidentiality depends on WiFi.
- The Worker and Telegram see metadata and, without ECIES, the commands. The Worker
  session is single-factor (password); there is no MFA.
- Worker login has no rate limit of its own; it relies on Cloudflare and a long
  password.
- The Worker covers remote access; no third network stack is included.
- Firmware updates are done over USB.
- There is no attestation or boot measurement.

## 9. Incident response

1. Revoke the bot token in BotFather.
2. Rotate the API key and the Worker secrets.
3. Change the WiFi or the PSK if physical access is suspected.
4. Review logs and Worker status.
5. If there is unknown firmware, reflash over USB.
6. Record the incident and the lesson.

## 10. Review

- Before a release: review AP, provisioning, secrets, Telegram, Worker and WSS.
- Before release: threat model + security review + flash dump.

## 11. References

- The ADRs.
- ADR-002, ADR-003, ADR-006.
- `docs/design/security.md` for implementation details.
