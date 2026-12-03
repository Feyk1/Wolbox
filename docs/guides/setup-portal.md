# Setup portal

> The screenshots use a demo network (`HomeLab-2.4G`), a synthetic pairing code
> and a synthetic API key. They do not show a real installation.

The setup portal is the page served by the device while the configuration AP is
open. It is the first screen after flashing and the recovery path when the WiFi
changes.

## 1. Open the AP

The AP opens in three cases:

- On first boot, before any WiFi is configured.
- From **System → Open configuration AP** in the LAN dashboard.
- After three quick resets, as the non-destructive recovery AP.

Connect the phone or laptop to the `Wolbox-XXXX` network and open
`http://192.168.4.1/`. The AP has no Internet access; that is expected.

![Setup portal](../assets/screenshots/portal.png)

| Element | What it does |
| :--- | :--- |
| Language selector | Switches English and Spanish. English is the default. |
| WiFi network | Lists the 2.4 GHz networks found by the device. `Choose a network` is the initial state. |
| Scan networks | Starts a scan. The number of networks appears directly under the selector. |
| SSID | The network name. It fills when you choose a network; you can also type a hidden SSID. |
| Password | The WiFi password. The eye button shows it while typing. |
| API key (optional) | 64 hex characters. Leave it empty to generate a new key; it is shown once after connecting. |
| Connect | Saves the configuration, connects to the WiFi and closes the AP. |
| Pairing code (PoP) | A one-time code at the bottom. It is sent automatically with the request; you do not need to copy or type it. |

The device only sees 2.4 GHz networks. A 5 GHz-only SSID will not appear; type it
manually if the router publishes it on both bands.

## 2. Scan and choose a network

![Scan results](../assets/screenshots/portal-scan.png)

1. Press **Scan networks**. The status line under the selector shows how many
   networks were found.
2. Choose a network from the list. The SSID field fills automatically.
3. If the network is hidden, type the SSID directly.

The list shows the SSID and signal in dBm. A weaker signal is still usable; move
closer to the router if the connection fails.

## 3. Enter the password and the API key

1. Type the WiFi password. Use the eye button to check it before connecting.
2. Leave **API key** empty to let the device generate one, or paste your own 64
   hex characters. If you paste one, the portal will not show a key card.
3. Press **Connect**.

The request is authorized with the pairing code that the page carries; the
collapsed **Pairing code (PoP)** section at the bottom is only a reference.

## 4. Save the API key

![Setup portal with the API key](../assets/screenshots/portal-key.png)

When the connection succeeds:

- The portal shows the assigned IP.
- If the device generated the key, the **API key** card appears with **Copy** and
  **Download**.
- The setup AP closes. Connect to the same WiFi and open `http://<ip>/`. On
  iOS, macOS and most Windows setups `http://wolbox.local/` also works; Android
  browsers usually need the IP.

Copy or download the key before leaving the page. It cannot be recovered. If it
is lost, open the configuration AP again with three quick resets and set a new
one.

Telegram and the Worker start immediately after the AP closes. Configure them in
**Channels** in the LAN dashboard.

## 5. Troubleshooting

| Symptom | What to check |
| :--- | :--- |
| `Wolbox-XXXX` does not appear | Wait a few seconds after boot; check that the board has power and the antenna is connected. |
| The portal does not open | Use `http://192.168.4.1/` exactly; some phones keep the mobile data route, so disable it temporarily. |
| No networks in the list | The device only scans 2.4 GHz; type the SSID manually for a hidden or 5 GHz-only network. |
| The connection fails | Check the password and move closer to the router. The portal returns to the form with an error. |
| The key card does not appear | You entered your own API key; the device kept it and did not generate a new one. |
| The AP closes before saving the key | Open the AP again with three quick resets and set a new key. |

## Related

- [Dashboard guide](dashboard.md)
- [Provisioning design](../design/provisioning.md)
- [Recover the AP](../runbooks/recover-ap.md)
- [Flash the firmware](../runbooks/flash.md)
