# Serenity Aquarium · test firmware

Based on EastMesh Serenity 1e8c526. This experimental build adds a fish to the radio and web companion. The normal Serenity version and OTA board identifier are retained. Installing a stock update removes the Aquarium feature. The M5 is outside this build.

## Install

Choose the exact board, memory and screen variant. T-Deck and T-Deck Plus use the same image. Back up the radio identity and settings before flashing. Verify the package with `sha256sum -c SHA256SUMS` from the unpacked directory.

- Existing Serenity with matching partitions — upload the file in **OTA** via the local firmware update control. Select the file for the running board. Leave power connected during reboot.
- First installation over USB — use the corresponding **USB** file ending in `-merged.bin` at address `0x0` on ESP32-S3. Full flashing can replace partitions and data. Never upload a merged file through OTA. Follow Serenity’s local build guide for USB details.
- Check the region and radio preset before transmitting. To return to stock, use the matching official Serenity OTA image.

## Raise a fish

1. Open the device web companion and choose **Settings → Aquarium → Enable pet**. Set a web password first on shared networks. By default Serenity allows access without a password. The radio owns the fish, so all browsers see the same state.
2. Choose **Show clock** and a nonzero screen timeout to see the aquarium when idle. Screen-off and night settings still take priority. Wake normally to return to chat. The web tank is available independently. On T-Deck, the bottom of device Settings also has Aquarium, care, hosting, destination and travel rows.
3. The egg hatches after five minutes of enabled uptime. Expect Young at one hour, Adult at six hours and Elder at three days. The fish continues aging with the display off. It does not die or age during power loss. Progress checkpoints every five minutes with additional writes after actions. Allow several seconds for settings to save.
4. Feed, clean and change colour through the controls. Every ten incoming direct or channel messages earns a meal while home and awake. Sleeping hours are 21:00 to 07:00 at the radio’s local time. Check the time zone if travel is locked. Without a valid clock the fish stays awake.

## Visit another device

Use matching MeshCore radio settings. Exchange adverts and add each radio to the other’s contacts. Choose a destination in the Aquarium control and select Visit once the fish has hatched. A visit sends the node name, fish identifier, life stage and appearance to the recipient. Hosting is off initially. **Allow visitors** accepts one visiting fish at a time. The local fish can travel while hosting.

- **LoRagotchi-DX** — Wait for Visiting. Use Recall to bring the fish back. Test the opposite direction by allowing visitors in Serenity and starting the visit from DX.
- **LoRagotchi-Aquarium** — Connect the desktop application to a separate LoRagotchi-RX running its normal USB, BLE or bridge setup. Visit that RX contact from Serenity. RX holds the original for about four seconds before starting its return. Allow for mesh delays. “Aquarium saved a copy” confirms RX storage. Check the desktop roster separately to confirm sync. The copy can remain after the original comes home. Serenity acts as the visiting DX peer and does not replace the RX adapter.
- **Recovery** — A busy host declines the request. Lost replies trigger bounded retries. If a visit remains unconfirmed, retry Recall. Use Recover locally only when the peer cannot return the fish. Restarting clears visits as in classic DX. A remote copy may remain. Guest reservations expire after five minutes and unattended guests after a day.

## Validation and limits

The host tests use the LFG1 handler from flackrat/LoRagotchi-DX 28ae9d4, DrToxic/LoRagotchi-RX 9980ac2 and the Aquarium Python client and SQLite store from both flackrat/LoRagotchi-Aquarium a01d9c8 and DrToxic/LoRagotchi-Aquarium 59127cc. They replace the physical transport with in-memory messages and a pipe. The scope is classic DX visits and Aquarium snapshot sharing. Additional Aquarium games, genetics and native RX transport are outside this feature.

Run from the Serenity checkout with the three source checkouts available locally.

```sh
g++ -std=c++17 -Isrc/helpers/ui tests/pet_state.cpp -o /tmp/pet-state
/tmp/pet-state
python3 tests/pet_interop.py /path/to/DX /path/to/RX /path/to/Aquarium
python3 tools/build-companion-panel.py --check
uv run pio run -e Heltec_v3_companion_radio_web
uv run pio run -e Heltec_v3_companion_radio_web -t mergebin
python3 tools/check-ota.py Heltec_v3_companion_radio_web
```

Hardware validation remains open. Start with one spare radio. Verify screen wake, Wi-Fi, history, incoming and outgoing chat, saved identity after reboot, idle current, free heap under traffic, visits in both directions, RX capture and a second OTA update before wider use.
