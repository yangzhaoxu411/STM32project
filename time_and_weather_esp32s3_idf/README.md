# ESP32-S3 IDF + Arduino VoiceHub Bring-Up

## Build prerequisites

- ESP-IDF 5.2 or newer
- Arduino-ESP32 as an ESP-IDF component
- `esp-sr` component available in the project dependencies
- Target board: `ESP32-S3-WROOM-1-N16R8`

## Build steps

```powershell
cd E:\STM32project\STM32project\time_and_weather_esp32s3_idf
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
```

## menuconfig checklist

- Enable the speech runtime components required by `esp-sr`
- Select the official wake-word model `wn9_xiaosurou_tts2`
- Keep the custom partition table enabled so the `model` partition remains available

## UART wiring

Existing mixed-protocol UART:

- `GPIO9` -> STM32 RX
- `GPIO10` -> STM32 TX
- `115200 8N1`

This line carries both the existing weather/device protocol and the new AI control/status protocol.

## I2S wiring

- `GPIO15` -> `SPH0645LM4H-1-8 DATA`
- `GPIO16` -> shared `BCLK`
- `GPIO17` -> shared `WS/LRCLK`
- `GPIO18` -> `NS4168 DIN`

Audio policy:

- physical shared I2S bus: `24 kHz`
- microphone uplink after software downsample: `16 kHz mono`
- amplifier playback: `24 kHz`

## AI UART commands

Start single-turn:

```text
REQ|AI_START|mode=single
```

Start chat mode:

```text
REQ|AI_START|mode=chat
```

Stop the active session and return to idle:

```text
REQ|AI_STOP
```

Abort the active round and force `interrupted`:

```text
REQ|AI_ABORT
```

Query current AI state:

```text
REQ|AI_STATUS
```

Typical state events:

```text
EVT|AI|state=idle
EVT|AI|state=listening|mode=single|source=wake
EVT|AI|state=listening|mode=chat|source=uart
EVT|AI|state=thinking|mode=single|source=wake
EVT|AI|state=speaking|mode=chat|source=uart
EVT|AI|state=interrupted|mode=chat|source=uart
EVT|AI|state=error|mode=single|source=system
ERR|AI_RUNTIME|code=frontend_feed_failed
```

## Manual smoke checklist

1. Power on the board and verify the existing web page still opens.
2. Send `REQ|AI_STATUS` and confirm an `EVT|AI|state=idle` response appears.
3. Speak the wake word `小酥肉` and confirm the device enters single-turn listening.
4. Ask one question after wake-word entry and confirm the round returns to `idle` after playback ends.
5. Send `REQ|AI_START|mode=chat` and confirm the device stays in chat mode across turns.
6. Send `REQ|AI_ABORT` during playback and confirm the device reports `interrupted`.
7. Verify the weather/device UART requests still work on the same `IO9/IO10` line.

## Verification notes

- Host smoke tests currently cover `voice_state`, Doubao session payload generation, and the VoiceHub VAD/cloud-handoff scaffold.
- Full `idf.py build` and hardware bring-up still need to be run in the target ESP-IDF environment.
