# Runbook — recover the AP

> The recovery AP does not erase the configuration. It is only replaced when a new
> configuration confirms.

## 1. When to use it

- The device does not respond on the LAN and there is no access to the UI.
- You changed the WiFi and the device was left without a network.
- You need to reconfigure the bot or the API key without access.

## 2. Open the AP

1. Disconnect power.
2. Connect and disconnect three times in a row, leaving less than 30 s between
   boots.
3. On the third boot, the device brings up the `Wolbox-XXXX` AP.
4. Connect to the AP from your phone.
5. Open `http://192.168.4.1/` (or wait for the captive portal).

If it does not appear:

- wait 10 s and scan again;
- try another phone;
- if it still does not appear, flash over USB (`docs/runbooks/flash.md`).

## 3. Configure

1. Enter SSID, password and the pairing code (PoP).
2. Optionally enter an API key, or leave it empty to generate one.
3. Send; the response is sent before the AP changes channel.
4. The device connects as STA and brings the AP down.
5. If the STA does not connect, it reverts to the previous configuration and
   restarts.

### 3.1 Lost API key

The board stores only a hash; the key cannot be recovered. To set a new one:

1. Open the AP with the procedure above.
2. Enter the WiFi credentials.
3. Either paste a known 64-hex key (`openssl rand -hex 32`) or leave the field
   empty and copy or download the generated key from the portal.
4. Save it before closing the page; it is shown only once.
5. Devices and the rest of the configuration are preserved.

After the AP closes, connect to the same WiFi and open `http://<board-ip>/` (or
`http://wolbox.local/`) to configure Telegram and Worker in **Channels**.

## 4. Verify

- `http://wolbox.local/` or the IP respond.
- `/api/v1/status` shows WiFi connected.
- The rescue channel (Telegram or API) responds.

## 5. What not to do

- Do not erase the previous config until the new one is confirmed.
- Do not change the WiFi via Telegram.
- Do not leave the AP open beyond the 10-minute window.
- Do not share the pairing code.

## 6. If nothing works

- Flash the merged binary over USB.
- If the NVS is corrupt, erase the flash over USB (`tools/flash.py --erase
  --yes`); this also removes the configuration.
- Record the incident and the cause.
