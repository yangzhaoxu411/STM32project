# UI UART Command Set

## Physical Link
- MCU side: `USART1`
- Pins: `PA9 -> TX`, `PA10 -> RX`
- Format: `115200, 8 data bits, no parity, 1 stop bit`
- Frame ending: `CRLF` (`\r\n`)

## Protocol Style
- Master sends commands beginning with `AT`
- UI replies with:
  - `OK`
  - `ERR:<reason>`
  - optional data lines beginning with `+`
- UI unsolicited reports use the `+UI:` prefix

## Master -> UI Commands

### Basic
- `AT`
  - reply: `OK`
- `AT+PING`
  - reply: `+PONG:UI`
  - reply: `OK`
- `AT+HELP?`
  - reply: multiple `+HELP:` lines
  - reply: `OK`
- `AT+SNAP?`
  - reply current UI snapshot summary
  - reply: `OK`

### Time / Weather / City
- `AT+TIME=2026,4,4,12,30,0`
- `AT+CITY=Shanghai`
- `AT+TEMP=26 C`
- `AT+WEATHER=Sunny`
- `AT+UV=Low`
- `AT+WEAR=Light coat`

### WiFi
- `AT+WIFI=1|OfficeNet|power-tools.local|http://192.168.4.1`
  - fields: `connected|ssid|mdns|url`
- `AT+WIFISAVED=OfficeNet|Lab5G`
  - up to 2 saved SSIDs
- `AT+WIFISCAN=OfficeNet|Lab5G|Phone-Hotspot`
  - up to 3 scanned SSIDs

### Other Runtime Status
- `AT+BTN=15`
  - decimal bitmask for the 4 home buttons

## UI -> Master Reports

### Boot / Presence
- `+UI:READY=UART1|115200`

### User Operations
- `+UI:SUPPLY=CV|0|1200|150`
  - mode `CV/CC`
  - output enabled `0/1`
  - voltage `centivolts`
  - current `centiamps`
- `+UI:LOAD=CC|0|120|150|100`
  - mode `CC/CP/CR`
  - output enabled `0/1`
  - current `centiamps`
  - power `deciwatts`
  - resistance `deciohms`
- `+UI:BTN=15`
- `+UI:CITY=Shanghai`

### WiFi / Weather Requests
- `+UI:WIFI_SCAN`
- `+UI:WIFI_CONNECT=OfficeNet|12345678`
- `+UI:WIFI_SELECT=OfficeNet`
- `+UI:WIFI_FORGET=OfficeNet`
- `+UI:WEATHER_REFRESH`

## Recommended Master Strategy
1. Power up and wait for `+UI:READY`.
2. Send `AT+TIME`, `AT+CITY`, `AT+TEMP`, `AT+WEATHER`, `AT+UV`, `AT+WEAR`.
3. Send `AT+WIFI`, `AT+WIFISAVED`, `AT+WIFISCAN`.
4. Keep listening for `+UI:` reports.
5. Whenever the external state changes, send the matching `AT+...` update back to UI.

## Notes
- Text fields should avoid `|`, `\r`, and `\n`.
- Empty field is allowed, for example: `AT+WIFI=0|||`.
- Recommended command pacing: one line, wait for `OK`, then send the next line.
