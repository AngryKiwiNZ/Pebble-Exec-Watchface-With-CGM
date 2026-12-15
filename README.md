# Executive CGM

Native synthetic watchface for Pebble Round 2. The public repository was empty, so the layout follows the design brief. The Getafix board uses Gabbro, a 260 × 260 circular 64-colour display. [Official board guide](https://developer.repebble.com/pebbleos/docs/boards/getafix/)

## Build and exercise

Install Node/npm, uv and the Linux runtime libraries in the [official SDK guide](https://developer.repebble.com/sdk/). The verified toolchain is pebble-tool 5.4.0, SDK 4.44 and its bundled ARM GCC 14.2.1. From the project directory:

```sh
uv tool install pebble-tool==5.4.0
pebble sdk install 4.44
./scripts/build.sh
./scripts/emulator-test.sh
```

The PBW is in build/. The emulator script installs it, sends uint32 AppMessage dictionaries to the running native face and saves eight PNGs under captures/. Running the build again may change package timestamps.

## Fixtures and controls

All values except local time and date are invented. Watch battery (80%), phone battery (65%) and 3,240 steps are fixed fixtures. No health records are read. Weather is independently disabled by default. Enable its static 18 °C sample with key 3. Nothing fetches weather. Battery integration can tolerate five minutes or more between updates.

- Key 1 selects missing (0), fresh (1), stale (2) or invalid (3). Startup shows missing. Fresh starts two minutes old and ages on minute ticks. The demo marks samples stale at 15 minutes, keeps their timestamp and suppresses their trend. Invalid injects a negative value. Missing and invalid clear the number and graph.
- Key 2 selects local schedule (0), day (1) or night (2). Schedule uses red from 22:00 until 07:00. Overrides apply to the current session.
- Key 3 selects weather hidden (0) or visible (1). Example: `pebble send-app-message --emulator gabbro --uint 1=1 2=2 3=1`.
- Each dot represents an individual invented observation. The horizontal axis spans three hours. The zero entries in fixtures/synthetic.h leave a gap. Older points age off the left edge. The upward arrow is the fresh fixture's trend.

The public SDK exposes coarse light levels via HealthMinuteData.light and health_service_get_minute_history. That interface returns health records and can return unknown light. This synthetic milestone uses the schedule and manual override. Actual low-light response, permission behaviour and record latency require an opt-in device trial. [Pebble Health API](https://developer.repebble.com/docs/c/Health_Service/)

## Android and device validation

xDrip+ emits a local Android new-estimate Intent when local broadcasting is enabled. Pebble documents UUID-addressed PebbleKit Android AppMessage delivery. These are candidate endpoints. Pair a Round 2 with the current Android Pebble app, sideload this PBW, and send synthetic fixture IDs from a minimal Android sender offline. Verify reconnect, background delivery with the phone locked, refusals, duplicates and source timestamps before choosing the bridge. Check display contrast, graph gaps and battery use on the physical watch. [xDrip+ broadcast implementation](https://github.com/NightscoutFoundation/xDrip/blob/master/app/src/main/java/com/eveningoutpost/dexdrip/utilitymodels/BroadcastGlucose.java) · [PebbleKit Android guide](https://developer.repebble.com/guides/communication/using-pebblekit-android/)

This is a secondary display. Phone alarms remain independent. There is no dosing logic, alerting, network client, telemetry, xDrip+ connection or real-data input in this watchface. Keep all real exports, credentials and private links outside the checkout. Before sharing, run git check-ignore against representative sensitive paths and inspect git status --short --untracked-files=all and the staged diff.
