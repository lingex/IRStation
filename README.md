# IRStation

DIY ESP32-C3 air-conditioner IR remote with a 128x64 ST7567 LCD, web control, and HTTP GET APIs.

## Hardware Pins

| Function | ESP32-C3 GPIO | Schematic Net |
| --- | ---: | --- |
| IR LED TX | GPIO1 | `IR_OUT` |
| IR receiver | GPIO3 | `IR_IN` |
| LCD reset | GPIO4 | `LCD_RST` |
| LCD D/C | GPIO5 | `LCD_DC` |
| LCD SCK | GPIO6 | `LCD_SCK` |
| LCD SDA/MOSI | GPIO7 | `LCD_SDA` |
| LCD backlight | GPIO8 | `LCD_BL` |
| Button 1 | GPIO9 | `B1` |
| Button 2 | GPIO0 | `B2` |
| Status LED | GPIO10 | `LED` |

The LCD is driven as an ST7567 128x64 display with U8g2 software SPI. Backlight is PWM dimmed on `LCD_BL`, treated as active-low because the schematic uses a P-channel MOSFET high-side switch. Each saved brightness is `0`-`100`; `0` turns the backlight off.

## IR Transmitter

`IR_OUT` is active-high. GPIO1 drives the SS8050 transistor Q2 through R14
(`1kΩ`), with R15 (`36kΩ`) pulling its base to ground. The IR LED is powered
from the 3.3V rail through R8 (`10Ω`). Firmware holds GPIO1 low as a push-pull
output with both internal pulls disabled, starting at the first step of
`setup()` and restoring that state after every send attempt. This also applies
when a protocol is rejected or sending fails.

To check the hardware after updating:

- At startup and after repeated commands, the IR LED should stay dark between
  transmissions. GPIO1 and Q2's base should be close to 0V while idle.
- Measure the idle voltage across R8. LED current is `I = V_R8 / 10Ω`; for
  example, `10mV` means `1mA`. A phone camera cannot determine LED current.
- If range remains poor with the idle current eliminated, check the 3.3V supply
  and transmit pulses, then compare with a known-good IR LED. Use an
  oscilloscope to measure transmit current; a multimeter averages the pulses.
  The BOM does not specify the emitter's exact model, so its continuous and
  pulsed current limits must be checked against the actual part's datasheet.

## LCD And Buttons

Normal mode:

- `B1` short press wakes the LCD backlight and shows a short LCD notice.
- `B1` long press enters LCD settings mode.
- `B2` short press toggles A/C power and sends IR immediately.
- `B2` long press cancels an active sleep preset in normal mode.

Start **Workday** or **Weekend** from the web UI, HTTP API or ESP-NOW.
The current Cool or Heat mode selects one of four profiles. Starting a preset
turns on the A/C and applies the start temperature. A start value of `0` keeps
the current temperature. Workday turns the A/C off at the next occurrence of
the configured time. Weekend changes to the target temperature and stays on.
Power commands cancel the preset. Manual temperature changes last until the
next scheduled action.

LCD settings mode edits a draft state only. `B1` short press moves to the next
available setting, `B1` long press commits the draft and schedules a debounced
save, `B2` short press moves the selected value forward, and `B2` long press
moves it backward. Unsupported settings for the selected protocol are skipped.
The four LCD brightness settings are adjusted in 5% steps: `D-ACT` (day wake),
`D-IDLE` (day idle), `N-ACT` (night wake), and `N-IDLE` (night idle).

Requests and buttons wake the backlight at the current period's `active`
brightness for 15 seconds. Existing ESP-NOW, IR receive, and scheduled-action
wake events also use this brightness. After 15 seconds without activity, the
backlight uses `idle` while the A/C is on and turns off while the A/C is off.
The open web page polls every 5 seconds, keeping the backlight awake.

`lcd.brightness` defines the day profile (defaults: active `45`, idle `10`).
`lcd.night` defines the night profile (defaults: active `35`, idle `0`) and
local `HH:MM` start/end times (defaults: `23:00` to `07:55`). The night period
includes the start time and excludes the end time, supports crossing midnight,
and is disabled when start and end are equal. Before the clock synchronizes,
the day profile is used. The selected period updates automatically.

The normal LCD page shows time/date as `11:10  Sep,27th` (24-hour time), AP/STA Wi-Fi status, signal bars, A/C
state, fan bars, swing, and indoor display light state when supported. Short
inverted notices appear for send/save/config/IR-learning events. The bottom
right status mark is `!` for IR error, `*` for recent IR send, `R` for recent
decoded A/C IR receive, and `S` for a pending config save.

## Wi-Fi

Runtime configuration is stored in the 192KiB LittleFS partition as `/config.json`.
Edit `data/config.json` before uploading the filesystem, or edit `/config.json`
with a web file tool after the device is running. After an in-place file edit,
call `/api/reload-config` or reboot so the firmware refreshes its in-memory
settings before the next control command writes the file again.

Runtime changes are saved with a 5 second debounce: each operation updates RAM
immediately, then writes `/config.json` after 5 seconds with no further
operation.

```json
{
  "id": "irstation-01",
  "wifi": {
    "ssid": "your-router",
    "password": "your-password"
  },
  "state": {
    "power": false,
    "temp": 26,
    "mode": "cool",
    "fan": "auto",
    "swing": false,
    "displayLight": true
  },
  "lcd": {
    "brightness": {
      "active": 45,
      "idle": 10
    },
    "night": {
      "start": "23:00",
      "end": "07:55",
      "active": 35,
      "idle": 0
    }
  },
  "ir": {
    "protocol": "KELVINATOR",
    "model": 1
  },
  "preset": {
    "weekday": {
      "cool": {
        "startTemp": 25, "time": "07:50", "action": "off",
        "steps": [{"afterStart": 60, "temp": 26}, {"beforeEnd": 30, "temp": 27}]
      },
      "heat": {"startTemp": 22, "time": "07:50", "action": "off"}
    },
    "weekend": {
      "cool": {"startTemp": 25, "time": "08:00", "action": "temp", "targetTemp": 27},
      "heat": {"startTemp": 22, "time": "08:00", "action": "temp", "targetTemp": 24}
    }
  }
}
```

Each profile accepts an optional `steps` array with up to four entries.
Omit it or use `[]` for a single starting temperature until the final action.
Each entry sets an absolute `temp` in whole degrees within the protocol range.
Use exactly one offset in whole minutes from 1 to 1439.

- `afterStart` counts from the actual start of this run.
- `beforeEnd` counts back from the off time or Weekend temperature change.

In the example, starting Workday Cool at 23:30 sets 25 °C, then 26 °C at
00:30, 27 °C at 07:20 and off at 07:50. Starting at 07:35 goes straight to
27 °C. Steps at or beyond the end are skipped. The controller orders steps
by execution time and uses the last listed temperature for ties. Saving
profile edits applies to future runs. Reloading the full config or restarting
the controller clears any active run.

If no SSID is configured, the device starts an AP named `IRStation` with password `12345678`. `include/secrets.h` is only an optional build-time fallback when `/config.json` is missing.
[EasyWiFi](lib/EasyWiFi/README.md) connects in the background at boot and after a disconnect. Each attempt allows 15 seconds for an IP address and retries start 30 seconds apart. After 3 minutes offline the protected AP opens on the configured ESP-NOW channel. A successful connection closes the AP and restores HTTP, mDNS, OTA and network time. Local IR and buttons remain active while offline.

With a saved SSID the device restarts after an hour of idle fallback operation. User input resets this timer. Status polling does not extend it. Active sleep presets, local settings and pending saves defer the restart.

When the device is in AP mode, the web UI shows a Wi-Fi setup panel. Saving
SSID/password updates `/config.json`; reboot the device to join the new network.

mDNS is enabled for the web interface and advertises an `_http._tcp` service on
port 80. The hostname is derived from the configured device `id`, converted to
a lowercase DNS-safe label. For example, `IRStation-01` is available at
`http://irstation-01.local/`. The active hostname and mDNS status are returned by
`/api/state` and shown in the web UI footer. Changing `id` through the config
editor reloads the mDNS responder immediately. Name resolution still depends on
mDNS/Bonjour support on the client device and local network.

The **Remote** view provides the A/C controls. Drag the dial or use the plus
and minus buttons to set the temperature. In Cool or Heat mode, choose
**Workday** or **Weekend** to run a sleep preset. Select **Edit** to change
a profile. Choose **Add step**, then **After start**, **Before off** or
**Before change**. The preview uses the device clock and assumes a start now.
**Save** applies edits across all four tabs.

**Settings** contains the A/C protocol and
remote profile, four LCD brightness controls and night times, IR receiver/learning, Wi-Fi setup, a collapsible
`/config.json` editor, firmware update, and debug messages. The config editor validates JSON in
the browser and again on the device, then saves and hot-loads supported settings.
Wi-Fi changes are marked as requiring a restart, and the editor includes a
device restart button. The browser remembers the selected view and opens
**Remote** on the first visit.

`id` is this receiver's ESP-NOW identity. ESP-NOW commands are JSON messages addressed with `to`, for example `{"to":"irstation-01","uid":"unique-id","cmd":"power","chk":"CRC32"}`. Use `"to":"all"` to broadcast to every receiver. Supported `cmd` values are `power`, `t_up`, `t_down`, `swing`, `light`, `weekday`, and `weekend`. `t_up` and `t_down` adjust the temperature by 1 C within the current protocol's limits, `swing` and `light` toggle their corresponding switches, and the latter two preset commands start the matching sleep preset. The `power`, `weekday`, and `weekend` commands may include `"dat":{"temp":24}` to set an integer temperature within the current protocol's limits as part of the same command; an absent or invalid value is ignored. `chk` is required and is the uppercase CRC32 of canonical JSON with top-level `chk` omitted. Repeated messages with the same `uid` are ignored after the first handled command.

## HTTP APIs

All control endpoints update the persisted state and send an IR command unless `send=0` is provided.
Control/config/send endpoints return HTTP 409 while the LCD is in settings mode,
so browser or automation commands cannot overwrite an in-progress button edit.

| Endpoint | Example |
| --- | --- |
| Current state | `/api/state` |
| Supported AC brands/protocols | `/api/protocols` |
| Partial control | `/api/control?power=on&mode=cool&temp=26&fan=auto&swing=off&light=on` |
| Power | `/api/power?value=toggle` |
| Temperature | `/api/temp?delta=1` or `/api/temp?value=25` |
| Mode | `/api/mode?value=heat` |
| Fan | `/api/fan?value=5` |
| Swing | `/api/swing?value=toggle` |
| Indoor display light | `/api/light?value=toggle` |
| Save sleep preset config | `/api/preset?wdCoolTemp=25&wdCoolTime=07:50&weCoolTarget=27` |
| Start sleep preset | `/api/preset/run?kind=weekday` or `/api/preset/run?kind=weekend` |
| Cancel active preset | `/api/preset/cancel` |
| Resend current state | `/api/send` |
| Confirmed IR and receive event queue | `/api/ir` |
| Raw pulse durations for a recent capture | `/api/ir/raw?sequence=42` |
| Apply learned A/C state | `/api/ir/apply` |
| IR protocol config | `/api/config?protocol=KELVINATOR&model=1` |
| LCD day brightness | `/api/config?dayActive=45&dayIdle=10` |
| LCD night brightness and period | `/api/config?nightActive=35&nightIdle=0&nightStart=23:00&nightEnd=07:55` |
| Wi-Fi config | `/api/config?ssid=YOUR_WIFI&password=YOUR_PASSWORD` |
| Read raw JSON config | `GET /api/config-file` |
| Validate, save, and hot-load raw JSON config | `POST /api/config-file` with the JSON document as the request body |
| Update application firmware | `POST /api/firmware` with raw `application/octet-stream`, Content-Length and HTTP Basic credentials (user `ota`, OTA password) |
| Restart device | `POST /api/restart` |
| Reload JSON config | `/api/reload-config` |
| API examples | `/api/help` |

Supported UI values:

- `power`: `on`, `off`, `toggle`
- `mode`: `auto`, `cool`, `heat`, `dry`, `fan`
- `fan`: `auto`, `1`, `2`, `3`, `4`, `5`
- legacy fan aliases are accepted: `low` -> `2`, `medium` -> `3`, `high` -> `4`
- `swing`: `on`, `off`, `toggle`
- `light` / `displayLight`: `on`, `off`, `toggle`
- `dayActive`, `dayIdle`, `nightActive`, `nightIdle`: `0`-`100`, saved as LCD backlight percentages
- `nightStart`, `nightEnd`: `HH:MM` in 24-hour format
- `kind`: `weekday`, `weekend`
- sleep preset config args: `wdCoolTemp`, `wdCoolTime`, `wdHeatTemp`,
  `wdHeatTime`, `weCoolTemp`, `weCoolTime`, `weCoolTarget`, `weHeatTemp`,
  `weHeatTime`, `weHeatTarget`
- `wdCoolSteps`, `wdHeatSteps`, `weCoolSteps` and `weHeatSteps` take a URL-encoded
  JSON array in the same format as `steps`. Omitting an argument preserves
  the saved steps. Send `[]` to clear them.
- a sleep preset `startTemp` value of `0` keeps the current temperature when
  the preset starts; scheduled off/target-temperature actions are unchanged

`/api/protocols` keeps the `protocols` string array and also returns a `models`
map for protocols with remote-model variants. The web UI shows a **Remote
profile** selector only when the selected protocol has multiple variants. This
is the remote-control profile, not the indoor-unit product model. Changing the
protocol without supplying `model` selects that protocol's default model;
invalid protocol/model combinations return HTTP 400. For example, GREE YBOFB
can be selected with `/api/config?protocol=GREE&model=2`.

`/api/state` includes `lcd` with the same brightness/night structure as the
configuration file. `device.currentBacklightBrightness` reports the actual
output percentage, and `device.backlight` indicates whether it is above zero.

`/api/state` includes a `capabilities` object for the selected protocol. The
firmware currently has explicit capability profiles for `KELVINATOR` and `GREE`;
other protocols use a conservative generic profile. Unsupported display-light
controls are hidden in the web UI and are not sent in IR commands.

The sleep preset schedule is implemented locally by the controller. It does not
rely on brand-specific A/C clock IR support. The active schedule is runtime
state; the four profile settings are saved in LittleFS. The LCD bottom row shows
the next action, e.g. `WDC 07:20 >27` or `WDC 07:50 OFF`. In `/api/state`,
`preset.time`, `nextEpoch`, `action` and `targetTemp` refer to that action.
While intermediate steps remain, `endTime` and `endTargetTemp` describe the
final action. Only Weekend uses the final target temperature.

The IR receiver listens continuously. It keeps the eight newest captures in a
newest-first queue in RAM returned by `/api/ir`. **Settings → IR messages**
shows the latest three captures with local 24-hour time (or uptime before clock
sync), protocol, decoded bit count, capture buffer length (`rawlen`) and decoded
hex data. Expand **Decoded state** to inspect A/C settings. **Protocol match**
compares the decoded protocol with the configured transmit protocol. Possible
brands come from the [library's protocol families](lib/IRremoteESP8266/SupportedProtocols.md).
For example, some Gree remotes use `KELVINATOR`.

Expand **Raw pulses (µs)** to view and copy the alternating mark and space
durations, starting with the first mark. The latest three captures retain
timings in RAM. Use the event's `sequence` with `/api/ir/raw` to fetch
`durationsUs`. The receiver reserves the first buffer slot, so a capture with
`rawlen` 280 has 279 durations. Older sequences return HTTP 404.

If a long capture decodes as a short GREE command, IRStation checks the
second half. **Recovered** indicates a validated KELVINATOR command.
**Partial decode** blocks learning until another valid A/C capture arrives.
`UNKNOWN` signals and capture overflows remain in the history as noise.
None of these failed captures replace the last confirmed A/C state.

`/api/ir/apply` saves the confirmed state and protocol/model without sending
IR. Add `protocol=0` to keep the configured protocol and model. The web UI
passes `sequence` to apply only the displayed capture. A changed sequence or
blocked learning returns HTTP 409.

The default IR protocol is `KELVINATOR`, configured in `platformio.ini` and mirrored in `data/config.json`. Change `/config.json` or call `/api/config?protocol=...&model=...` after flashing. The exact protocol must match your air conditioner for IR sending to work.

## Build

The custom 4MiB partition table uses two 1.875MiB OTA application slots and a
192KiB LittleFS partition, with no unallocated tail space.

| Partition | Offset | Size |
| --- | --- | --- |
| NVS | `0x9000` | 20KiB |
| OTA metadata | `0xe000` | 8KiB |
| app0 (ota_0) | `0x10000` | 1920KiB |
| app1 (ota_1) | `0x1f0000` | 1920KiB |
| littlefs | `0x3d0000` | 192KiB |

For the first installation or migration from the factory-only partition table,
back up `/config.json` through the web config editor, save it as `data/config.json`,
then upload both firmware and filesystem over USB. The filesystem moves to a new
offset; the partition change cannot be installed through an ordinary OTA update.

```powershell
pio run -e esp32c3 --target upload
pio run -e esp32c3 --target uploadfs
```

For browser updates, open **Settings → Firmware update**, choose the ESP32-C3
application image `.pio/build/esp32c3_ota/firmware.bin`, enter the OTA password
and select **Update firmware**. Keep the device powered until it restarts.
The web interface uses plain HTTP. Use it only on a trusted network. The
combined factory image, bootloader, partition table and filesystem are for
USB flashing.

ArduinoOTA is also available on port 3232 in STA or fallback AP mode.
Both update methods use the same password. The stock build uses `irbox` for OTA, matching `platformio.ini`. Set
`IRSTATION_OTA_PASSWORD` in `include/secrets.h` and update the upload flag
`--auth` together. If only a custom AP password is defined, OTA uses it too.

```powershell
pio run -e esp32c3_ota --target upload --upload-port irstation-01.local
```

Use `192.168.4.1` when connected to the fallback AP. Firmware OTA preserves
`/config.json` and reboots after success. Pending configuration is saved before
updating; uploads are rejected during LCD settings mode or a pending restart.
Filesystem uploads use USB only. Each firmware must fit within 1,966,080 bytes;
the OTA environment checks the same limit during builds.
