# Microphone mute switch (plan, not built yet)

Goal: a physical switch (toggle or slide) that tells the firmware to stop
listening. Researched 2026-12-13 from Waveshare's schematic
(https://files.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-7B/ESP32-P4-WIFI6-Touch-LCD-7B.pdf,
page 1 = circuit, page 2 = board layout) and the wiki
(https://www.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-7B). The wiki itself has no header pinout.

## Expansion headers

Two 12-pin PH2.0 (JST PH, 2.0 mm) connectors on the bottom edge.

**P1** (bottom right). Silkscreen left to right, i.e. pin 12 down to pin 1:

| Silkscreen | BAT | GND | 3V3 | VO4 | GND | IO46 | IO47 | IO48 | IO49 | IO50 | IO51 | IO52 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Pin | 12 | 11 | 10 | 9 | 8 | 7 | 6 | 5 | 4 | 3 | 2 | 1 |

**P3** (bottom left). Silkscreen left to right: 3V3, GND, IO2, IO3, IO4, IO5,
IO28, IO29, IO30, IO31, IO34, IO36. Schematic pins: 1 GPIO36, 2 GPIO34,
3 GPIO31, 4 GPIO30, 5 GPIO29, 6 GPIO28, 7 GPIO5, 8 GPIO4, 9 GPIO3, 10 GPIO2,
11 GND, 12 ESP_3V3.

The other PH2.0 4-pin headers are I2C (GPIO7/8, already used by touch and
the codecs), UART, CAN (GPIO21/22) and RS485 (GPIO26/27).

## Which pin

- **Use IO49 (P1 pin 4)**; IO50-IO52 are equally good. Their I/O supply
  (VDDPST_6, chip pin 95) is ESP_3V3, and nothing on the board or in this
  firmware uses them.
- **OK:** IO28-IO31 on P3 (3.3 V, unused).
- **Avoid IO46-IO48:** their I/O supply (VDDPST_5) is ESP_LDO_VO4, the SD
  card rail (also on P1 pin 9). The firmware only configures LDO channel 3
  (`esp_ldo` in the hardware file), so their logic level is uncertain.
- **Avoid IO34 / IO36:** ESP32-P4 strapping pins (read at boot); IO36 has a
  10K pull-up to 3V3 on the board. A switch held closed could stop it booting.
- **IO2-IO5** are the JTAG pins: usable, but no reason to pick them.
- Already used by this firmware: GPIO7/8 (I2C), 9-13 (I2S), 14-19 (SDIO to
  the ESP32-C6), 23 (touch reset), 32 (backlight PWM), 33 (display reset),
  53 (amplifier enable), 54 (C6 reset).

## Wiring

Switch between **IO49 (P1 pin 4)** and **GND (P1 pin 8 or 11)**. No
resistor: the firmware enables the internal pull-up, so closed = muted
(reads low), open = live. Any SPST / SPDT switch. Connector: a JST PH 2.0 mm
12-pin housing or a pre-crimped PH2.0 12-pin cable; only two wires are needed.
Before wiring, check the GND pin with a meter against the USB shell; the pin
order above is from the schematic and silkscreen, not measured.

## Firmware plan

- `binary_sensor: platform: gpio`, pin GPIO49, `mode: input + pullup`,
  `inverted: true`, debounce (`delayed_on_off: 50ms`); exposed to HA as
  "Microphone muted".
- On muted: `micro_wake_word.stop` and stop the voice assistant. On
  unmuted: start the wake word again (unless the media player is playing).
- **Catch:** `local/hardware/media_player-voice_assistant.yaml` restarts
  `micro_wake_word` when the media player stops. Every such restart must
  check the switch, or music ending would silently unmute.
- Show a "mic muted" icon on the screen.

This is a software mute: the microphones stay powered. The layout shows the
mics at **MIC1 / MIC2** on the bottom edge. If those are plug-in
connectors rather than solder pads, a switch in the mic leads would cut them
physically, the stronger privacy option. Check with the case open.
