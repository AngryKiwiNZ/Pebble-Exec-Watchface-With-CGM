# Executive CGM for Pebble Round 2

**v0.3.3 · Android + xDrip+ · Gabbro 260 × 260**

Executive CGM puts the latest glucose reading, its age, a trend arrow and a three-hour graph below a large 24-hour clock. The same layout switches to red in darkness and overnight.

| Day mode | Night mode |
| :---: | :---: |
| ![Day mode at 10:08 with a green 6.3 reading and a three-hour graph falling from 16.8 to 3.8 before rising](docs/day-range-1008.png) | ![Night mode at 10:08 with the same reading and graph in red](docs/night-range-1008.png) |

*Both previews show the same 36 synthetic readings at five-minute intervals. The graph peaks at **16.8 mmol/L**, drops to **3.8**, then climbs back to **6.3** at the dot.*

### How the BG colour changes

![Four daytime readings from the graph in order. Red 16.8, yellow 12.1, red 3.8 and green 6.3 mmol/L.](docs/bg-colour-examples.png)

The **large daytime digits** change colour with the reading. In these snapshots, 16.8 is red, 12.1 is yellow, 3.8 is red and 6.3 is green. In v0.3.3 the daytime graph stays mint. Night mode keeps the entire display red.

#### Enhancement preview · Colour-coded graph line

![Experimental daytime graph with a red peak, yellow descent, green in-range section, red dip and green recovery](docs/bg-line-preview.png)

Follow the **graph line** from left to right. The synthetic peak at **16.8 mmol/L** is red. As the reading falls, the line turns yellow at 14.0 and green at 10.0. The short red dip marks readings below 4.0, including the low of **3.8**. The line returns to green and ends at **6.3**.

This emulator preview uses the experimental v0.3.4 build and the same readings as the examples above. Night mode remains entirely red.

> **Experimental secondary display.** Keep primary CGM alerts and dosing decisions independent. The face has no alarms or dosing logic. Check the reading age even when the digits are green.

## Set up the watchface

1. Pair a Pebble Round 2 with the Pebble app on Android. Use a version with `Pebble.subscribeToSource` and the Phone State and Weather sources for the full display.
2. Enable the local Web Service in xDrip+ on the same phone. The companion reads `http://127.0.0.1:17580/sgv.json?count=36`. It does not send credentials. Keep the service local and leave security controls in place.
3. Enable Pebble Health and put your preferred location first in the Pebble app's weather list.
4. [Build the PBW](#build-and-test), transfer it to Android and open it with the Pebble app. Installing replaces an earlier Executive CGM face with the same UUID.
5. Grant **Local Network** for xDrip+, **Health** for steps and light readings, and **Location** for the Pebble weather feed. Select Executive CGM as the active watchface.

## Read the display

The large BG digits use the displayed value rounded to one decimal place. These are fixed display colours. At night the entire face is red regardless of the reading.

| Daytime BG (mmol/L) | Digit colour |
| --- | --- |
| Below 4.0 | Red |
| 4.0–10.0 | Green |
| 10.1–14.0 | Yellow |
| Above 14.0 | Red |

- **Trend and history** — The arrow follows the xDrip+ direction. Unknown directions hide the arrow. The three-hour graph has hourly markers and a dot for the newest sample. Its vertical scale adjusts to the data. Gaps over 7½ minutes break the line.
- **Age** — The watch calculates minutes since the source timestamp, even if the phone disconnects. At 15 minutes it shows **STALE** and hides the arrow. The last value retains its colour.
- **Batteries** — The watch icon shows watch charge. The phone icon shows phone charge, **ON** when connected without a percentage, or **OFF** when disconnected. A connection alone cannot confirm a fresh reading.
- **Weather and steps** — The footer shows the first saved location's temperature in °C, a sun, cloud, rain or snow icon when recognised, and today's Pebble Health steps. Steps refresh on Health events and minute ticks. Dashes indicate unavailable data.

## Automatic night mode

From **22:00 to 07:00 local time**, the face stays red and skips ambient light checks. During the day, it reads the current partial Pebble Health minute every 30 seconds. A dark reading triggers a second check 10 seconds later. If both are dark, the face turns red. It resumes 30-second checks and returns to daytime colours on a light, missing or invalid sample.

Allow roughly **10–41 seconds** for darkness detection. A check exactly on a minute boundary retries one second later. For a daytime test, cover the face for about 45 seconds with the backlight off, then uncover it and allow another 30 seconds. The firmware may reuse a previous light reading while the backlight is on.

Automatic switching has been confirmed on a physical Round 2. Moving from five to 30 seconds cuts routine checks by about 83%. Actual battery savings have not been measured.

## Troubleshooting and privacy

| Symptom | What to check |
| --- | --- |
| No reading | Check xDrip+ has data, the local Web Service is running and Local Network access is granted. An empty response or failed request clears the digits and graph. |
| Invalid reading | Check the phone and watch clocks and the source data format. Malformed data, future timestamps or an invalid latest value clear the digits and graph. |
| STALE | Check the source timestamp in xDrip+ and the phone connection. |
| No phone percentage or weather | Check the Pebble app version, saved weather location and permissions. A stalled feed can leave an old value until an update, error or disconnect. |
| Missing steps or daytime light response | Check Pebble Health and Health access. The overnight schedule works independently. |

The PebbleKit JS companion polls xDrip+ every three minutes. It sends changed glucose data over Bluetooth and resynchronises on watch requests at launch or reconnect. Phone battery and weather updates travel separately. The face makes no direct external weather request and does not persist glucose history or log readings. Use synthetic data for screenshots, tests and bug reports.

The companion expects numeric `date` in Unix milliseconds, `sgv` in mg/dL and a Nightscout `direction`. It accepts input values from 20 through 600 mg/dL and divides by 18 for mmol/L. Each of up to 36 samples carries two little-endian 16-bit values, seconds before the latest timestamp and tenths of mmol/L.

## Build and test

Use Pebble Tool 5.4.0, SDK 4.44, Node.js and Bash on Linux. The light tests also need a C compiler. Run from the repository root with the SDK installed.

```sh
./scripts/build.sh
node scripts/test.js
node scripts/status-test.js
./scripts/test-light.sh
```

The installable file is under `build/*.pbw`. To invoke the SDK's Waf directly, use `./scripts/sdk-build.sh`. Set `PEBBLE_SDK_ROOT` if SDK 4.44 is installed outside the default Linux location.

The Node tests exercise the bundled JavaScript with synthetic requests, source updates and Bluetooth acknowledgements. The C test checks the light timer at all 60 starting seconds of a minute. For optional visual checks, use a disposable Gabbro emulator in UTC.

- `./scripts/emulator-test.sh` installs the face and captures fresh, stale, missing and invalid states by day and night.
- `./scripts/bg-colors.sh` checks the BG colour boundaries and red night mode using Python 3 and Pillow. Daytime colour checks require a light environment. A dark emulator can trigger automatic red mode.

Both scripts change the emulator clock and save screenshots under `captures/`. Keep personal records, credentials and device exports out of commits.

## Version history

| Version | Changes |
| --- | --- |
| **0.3.3** | Reduced routine light checks to every 30 seconds, added a 10-second confirmation and retained overnight suspension. |
| **0.3.2** | Sampled the in-progress Health minute independently of clock ticks, with five-second checks and a minute-boundary retry. |
| **0.3.1** | Added daytime BG colours and emulator tests for each cutoff. |
| **0.3.0** | Added live steps, phone battery, weather, manifest v2 permissions and experimental darkness detection. Replaced the test footer with live status. |
| **0.2.0** | Reconstructed the xDrip+ companion, on-watch ageing, trend arrows, connected graph with gaps, Rajdhani typography and live watch battery using the original UUID. |
| **0.1.0** | Native Round 2 prototype with synthetic readings, status icons and scheduled red mode. |

## Credits

[Rajdhani Bold and SemiBold](https://github.com/google/fonts/tree/main/ofl/rajdhani) are bundled under the [SIL Open Font License](resources/fonts/OFL.txt). The phone integration uses the [Pebble mobile app source API](https://github.com/coredevices/mobileapp/tree/e806799acd4e7ccc86c890c1245eab5eba7e9dea) and the [xDrip+ local Web Service](https://github.com/NightscoutFoundation/xDrip/blob/master/Documentation/technical/Local_Web_Services.md).
