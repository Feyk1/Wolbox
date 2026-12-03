# Glossary

> Project terms. If a term is not here, it is defined in the document that
> introduces it and added to this list.

| Term | Meaning |
| :--- | :--- |
| **WoL** | Wake-on-LAN: waking a machine with a magic packet over Ethernet. |
| **WoWLAN** | Wake-on-WLAN: waking a sleeping machine over WiFi; depends on the NIC and the AP. |
| **Magic packet** | 6 `FF` bytes + 16 repetitions of the MAC; 102 bytes, UDP 9 (or 7). |
| **S3 / S5** | ACPI power states: suspend (S3) and soft off (S5). |
| **Limited broadcast** | `255.255.255.255`; does not cross routers. |
| **Directed broadcast** | The subnet broadcast address (e.g. `192.168.1.255`). |
| **AP** | Access Point: the ESP32 creates `Wolbox-XXXX` for configuration. |
| **STA** | Station: the ESP32 connected to the home WiFi. |
| **PoP** | Proof-of-Possession: proof that whoever is configuring is present. |
| **Captive portal** | Automatic redirection to the configuration UI when joining the AP. |
| **NVS** | ESP-IDF Non-Volatile Storage; key-value pairs in flash. |
| **Rollback** | Reverting to the previous configuration if the new one does not confirm. |
| **Slot A/B** | Configuration copy; the inactive one is written and then confirmed. |
| **Dirty boot** | A boot that did not reach `dirty=0` at 30 s. |
| **Dirty boot counter** | NVS counter that opens the AP after three dirty boots. |
| **mDNS** | Resolution of `wolbox.local` on the LAN; fails on some Android devices. |
| **LittleFS** | Filesystem for the UI in the `storage` partition. |
| **PWA** | Progressive Web App; installable only in a secure context (Worker HTTPS). |
| **Worker** | The user's Cloudflare Worker; serves the UI and the WSS relay. |
| **Durable Object (DO)** | Stateful Cloudflare object that holds the WebSocket. |
| **WebSocket Hibernation** | The DO sleeps without traffic and is not billed for clock time. |
| **WSS** | WebSocket over TLS. |
| **AES-GCM** | Authenticated encryption; used for secrets in NVS. |
| **SHA-256** | Cryptographic hash; used for the API key and integrity. |
| **CRC32** | Non-cryptographic checksum; used to detect config corruption. |
| **Bearer** | `Authorization: Bearer <token>` header for the API. |
| **Allowlist** | List of authorized `chat_id`s in Telegram. |
| **Rate limit** | Request limit per IP/token/time. |
| **HIL** | Hardware-in-the-loop: tests that run firmware on the real board. |
| **Soak** | Long-running test to detect leaks and reconnections. |
| **OUI** | Vendor prefix of a MAC; used in scanning. |
| **ARP** | Protocol for resolving IP→MAC addresses on the LAN. |
| **ICMP** | Ping; used to check whether a machine responds. |
| **PDR** | Product Decision Record: a non-architectural decision. |
| **ADR** | Architecture Decision Record: a decision costly to reverse. |
