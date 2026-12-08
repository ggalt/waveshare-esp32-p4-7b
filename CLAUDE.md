# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an ESPHome development workspace for building touchscreen control panels that connect to Home Assistant. It contains:

- **Standalone YAML configs** (root level and in the 'pages' subdirectory) -- device-specific configurations being actively developed
- **`esphome-modular-lvgl-buttons/`** -- a **git submodule** (`agillis/esphome-modular-lvgl-buttons`, pinned at `b1892eb`) providing modular, reusable LVGL UI components for ESP32 touchscreen devices. We cannot push to it, so **never edit files inside it** -- any edit there is lost on clone.
- **`local/`** -- project-owned copies of library files that needed changes (P4 hardware definition, media player/voice assistant, theme style, loading screen). The root config `!include`s these instead of the submodule versions. To change another library file, copy it into `local/` at the same relative path and repoint its `!include` in the root config.
- **`voice_commands/`** -- Home Assistant conversation-trigger automations for voice control (see "Voice Commands" below). Git is the source of truth; they are deployed to the HA server.
- **`custom_sentences/`** -- Assist custom sentences (`<lang>/*.yaml`) that add phrasings to HA's *built-in* intents, deployed alongside `voice_commands/`
- **`custom_templates/`** -- HA custom Jinja macros (`*.jinja`) imported by the automations (`{% from 'music.jinja' import music_target %}`), deployed to `/config/custom_templates/`
- **`scripts/`** -- helper scripts (`ha-voice-sync.sh`; `fix-album-tags.py` fixes ALBUMARTIST/album-title tags in the MP3 library, see its docstring)
- **`tests/`** -- test and experimental configuration files
- **`secrets.yaml`** -- WiFi credentials and location data (gitignored, never commit)

## Common Commands

```bash
# Activate the virtualenv first
source ~/esphome-venv/bin/activate

# Validate a config without building (fast feedback loop)
esphome config <file>.yaml

# Build and flash a device (compile + upload)
esphome run <file>.yaml

# Compile only (no upload)
esphome compile <file>.yaml

# View device logs
esphome logs <file>.yaml

# Clean build artifacts for a device
esphome clean <file>.yaml
```

All commands run from the project directory (`/home/esp32Dev/espHomeProjects/waveshare-esp32-p4-7b/`). ESPHome is installed in a virtualenv at `/home/esp32Dev/esphome-venv/`. The installed version is 2026.10.2; the minimum supported is 2026.7.0 (new `image:` platform format). `micro_wake_word` uses the built-in ESPHome component (the old local override in `components/` was removed -- upstream already uses an 8192-byte inference stack on the P4).

**Validation workflow:** Always run `esphome config <file>.yaml` before `esphome run` to catch YAML errors quickly. The `config` command outputs the fully merged/resolved configuration, making it useful for debugging package composition issues.

## Architecture: How Configs Compose

ESPHome YAML configs use a **package/include system** for modularity. A typical device config works like this:

1. **Root YAML file** (e.g., `waveshare-esp32-p4-wifi6-touch-lcd-7b.yaml`) -- defines the device name, substitution variables, and pulls in packages
2. **Hardware file** (`local/hardware/waveshare-esp32-p4-wifi6-touch-lcd-7b.yaml` for this device; other boards in `esphome-modular-lvgl-buttons/hardware/*.yaml`) -- defines chip variant, pin mappings, display driver, touchscreen, backlight, and audio hardware for a specific board
3. **Common packages** (`esphome-modular-lvgl-buttons/common/*.yaml`) -- shared configs for WiFi, OTA, colors, fonts, themes, time sync
4. **Button/widget packages** (`esphome-modular-lvgl-buttons/buttons/*.yaml`) -- reusable LVGL UI components included with `!include` + `vars:` for parameterization
5. **Page packages** (`esphome-modular-lvgl-buttons/pages/*.yaml`) -- full-screen layouts (boot screen, info screen, color picker)

The composition pattern in a root config:
```yaml
packages:
  wifi: !include esphome-modular-lvgl-buttons/common/wifi.yaml
  hardware: !include esphome-modular-lvgl-buttons/hardware/<board>.yaml
  button_1: !include
    file: esphome-modular-lvgl-buttons/buttons/switch_button.yaml
    vars:
      uid: button_1
      row: 0
      column: 0
      entity_id: "switch.my_device"
```

**Key merge behavior:** when ESPHome merges packages, **duplicate top-level keys are merged, not overwritten**. This is how multiple packages can each contribute `sensor:`, `binary_sensor:`, `lvgl:` entries that combine into one config.

### The `!extend` Pattern

Packages use `!extend` to add widgets to pages defined elsewhere. For example, each button package extends `main_page` to inject its widget into the grid:
```yaml
lvgl:
  pages:
    - id: !extend ${page_id | default("main_page")}
      widgets:
        - container: ...
```

The `| default()` filter provides fallback values for optional `vars:` parameters. Button packages typically require `uid`, `row`, `column`, `entity_id`, `text`, and `icon` but have optional params like `page_id`, `row_span`, and `column_span` with defaults.

### Script Contracts Between Packages

The `backlight_time.yaml` package calls `script.execute: time_update` every minute and on time sync. The **root config must define this script** to update any time-displaying widgets. See `waveshare-esp32-p4-wifi6-touch-lcd-7b.yaml` for the pattern.

Similarly, the root config must define `script: update_loading_page` if using the loading screen package (`local/pages/loading_480px.yaml`), triggered via `on_boot`.

## Voice Commands (Home Assistant)

`voice_commands/*.yaml` are HA automations (`trigger: platform: conversation`) that handle voice requests from the device. HA loads them from `/root/config/automations/voice_commands/` via `automation: !include_dir_merge_list automations/` (recursive -- anything `.yaml` under `automations/` is loaded).

- **Git is canonical.** Edit locally, commit, then deploy with `scripts/ha-voice-sync.sh push`. Never edit them on the server.
- The script syncs three folders, each with its own marker, backups and reload, in this order: `custom_templates/` → `/root/config/custom_templates/` (`homeassistant.reload_custom_templates`), `voice_commands/` → `/root/config/automations/voice_commands/` (`automation.reload`) and `custom_sentences/` → `/root/config/custom_sentences/` (`conversation.reload`).
- `scripts/ha-voice-sync.sh status` -- deployed commit vs. HEAD, and server drift
- `scripts/ha-voice-sync.sh pull [--apply]` -- diff (or copy) the server's files into the local folders
- `push` deploys the committed HEAD only (refuses with uncommitted changes in either folder), refuses if the server changed since the last push (`--force` overrides), backs up to `/root/config/<folder>_backups/` (outside `automations/` so backups aren't loaded), runs `ha core check` with automatic rollback, records the commit in `<remote dir>/.deployed-commit`, and reloads.
- **Automation vs. custom sentence:** a conversation-trigger automation *overrides* any built-in intent its sentence matches, and can't see device-scoped state like voice timers. To add phrasings or change the reply of a built-in intent, use `custom_sentences/` instead.
- Each `voice_commands/` file is a YAML list of automations; every entry needs a unique `id:` (the script warns if missing).
- Access: `ssh ha` (`~/.ssh/config`) → HA "Terminal & SSH" add-on at `homeassistant.local` (192.168.1.189). The SSH key has a passphrase -- if ssh fails with `Permission denied (publickey)`, the user must run `ssh-add` in their own terminal.
- The automation reload needs a long-lived HA token in `~/.config/ha-voice-sync/token` (the add-on's own token can't call the Core API); without it, reload by hand in Developer Tools → YAML → Automations.
- **Test a command without the device:** `POST /api/conversation/process` with `{"text": "...", "language": "en"}` and the token above returns the spoken reply. Commands that add or check off items change the user's real lists -- only test read-only ones unless asked.

### Voice timers (`timers.yaml`, `custom_sentences/en/timers.yaml`)

Voice timers are HA's **built-in Assist timers** (`HassStartTimer`, `HassCancelTimer`, `HassTimerStatus`, ...), not `timer.*` helper entities. HA keeps them per satellite (in memory -- lost on HA restart) and sends start/update/cancel/finish events to the device that set them; the `voice_assistant: on_timer_*` triggers in `timers.yaml` are what advertise timer support. The alarm announces finished timers by name ("Your pizza and pasta timers have finished") via `tts.speak`, and saying the wake word dismisses it.

- Built-in sentences: "set a [pizza] timer for 5 minutes", "cancel the pizza timer", "cancel all timers", "pause/resume timer", "add 5 minutes to the pizza timer", "timer status", "how much time is left on the pizza timer". Built-in "timer status" only reports the timer that finishes first.
- Built-in `HassStartTimer` only takes a name as "timer named/called X for 5 minutes" or "5 minute timer for X"; for "set an apple timer for 5 minutes" it silently drops the name. `custom_sentences/en/timers.yaml` adds that form (article required, so the unnamed "set a timer for..." still goes to the built-ins). Custom sentences can use the built-in lists (`{timer_minutes:minutes}`) and expansion rules (`<timer_set>`).
- `custom_sentences/en/timers.yaml` also adds "what timers do I have", "list my timers", "do I have any timers", "how many timers are running", ... to `HassTimerStatus` with a `list_timers` response that names every timer and its time left.
- Never add a conversation-trigger automation for timer sentences: it would override the built-in intent.
- **Check sentence matching without running anything:** websocket `conversation/agent/homeassistant/debug` with `{"sentences": [...], "language": "en"}` returns the matched intent, slots and `source` (`custom`/`builtin`) for each sentence.
- **Testing:** `POST /api/conversation/process` with `"device_id"` = the satellite's device (`{{ device_id('assist_satellite.waveshare_esp32_p4_wifi6_touch_lcd_7b_assist_satellite') }}`) runs timer commands as that device. Status queries are read-only; starting a timer will ring on the real device.

### AnyList commands (`voice_commands/anylist_commands.yaml`)

AnyList lists are to-do entities from HA's **built-in `any_list` integration**, driven with `todo.*` actions (`add_item`, `get_items`, `update_item` with `status: completed` = checked off in AnyList). The old custom `anylist` integration (kevdliu, `anylist.*` actions) is defunct -- don't use it.

| Command | Sentences (`{list_name}` optional) |
|---|---|
| Add | `add {item} to (the\|my) [{list_name}] list`, `put {item} on ...` |
| Read unchecked items | `what's on / what is on / read (the\|my) [{list_name}] list` |
| Check off | `(remove\|delete) {item} from ...`, `(check\|cross\|take) {item} off ...`, `(check\|cross) off {item} (from\|on) ...` |
| List the lists | `what lists do I have`, `what are my lists`, `(list\|name\|read) [all] [of] my lists`, ... |

- No list name (or "shopping") = default list `todo.alexa_shopping_list_2` ("Alexa Shopping List"). The other lists are Cabin Shopping List, Hardware, Penzey's, Pittsfield Groceries, Twain Harte Hardware and Twain Harte To Do (entity ids end in `_2`).
- **Spoken name → entity map** is the `anylist_lists` YAML anchor in the first automation, reused by the others via `*anylist_lists`. Keys are normalized spoken names (lowercase, letters/spaces; the `anylist_resolve` step also fixes STT variants -- "Twain Harte" is heard as "Twayne Hart"/"Twin Heart"/"Twainheart", Penzey's as "Penzies"/"Pansy's", etc. -- one regex per name; also "grocery", "todo", hyphens). To add a list or alias, add one line there.
- Each command handles both the default and named-list sentences in **one automation**. Don't split named lists into separate automations: `{list_name}` is a wildcard, so it would also match "the shopping list" and two automations would compete.
- "List the lists" reads lists from `integration_entities('any_list')`, so new AnyList lists appear there automatically (by friendly name) before they're added to the map.
- Item cleanup: trailing punctuation and a leading "the/some/a/an" are stripped; added items are capitalized; check-off matches case-insensitively against unchecked items.

### Music commands (`music_search.yaml`, `music_streaming.yaml`, `music_playback.yaml`)

Music plays on the **speaking device's music target**, from `music_target(trigger.device_id)` in `custom_templates/music.jinja`. Every music automation starts with `music: "{% from 'music.jinja' import music_target %}{{ music_target(trigger.device_id) }}"` and `player_entity: "{{ music.player }}"`, then branches on `music.backend` where the systems differ.

| Device (HA device name) | Backend | Player | Screen (`display`) |
|---|---|---|---|
| Waveshare ESP32-P4 Touch LCD 7B | `lms` | `sensor.waveshare_esp32_p4_touch_lcd_7b_player_entity` (`media_player.picoreplayer_5`, "Office") | `select.office_waveshare_..._display_page` |
| Kitchen Echo (HA Voice PE) | `ma` | `media_player.kitchen_echo` (Music Assistant, Sendspin) | none |

- **Add a device:** one row in the `devices` map in `music_target` (key = device name lowercased, spaces/hyphens → `_`). An unlisted device that publishes `sensor.<name>_player_entity` is treated as `lms`. With no player, or an unavailable one, `music.error` is a sentence that each automation speaks and stops (`*need_player`).
- **`lms`** (Lyrion, server `input_text.lms_server_ip` = 192.168.1.10:9000): `squeezebox.call_query` / `call_method`, LMS album ids, favorites radio, Pandora (Pyrrha), LMS mixer volume.
- **`ma`** (Music Assistant): `music_assistant.search` (needs `config_entry_id` = `music.config_entry`; `response_variable`, results in `.albums` / `.artists` / `.radio` with `uri`, `name`, `artists[].name`) and `music_assistant.play_media` with the `uri`; volume/mute via `media_player.*`; radio searches TuneIn. **Pandora on MA** comes from MA's Pandora provider (added 2026-12-08): it syncs the user's stations into MA's library radio (`music_assistant.get_library` `media_type: radio`, ~244 items, plus TuneIn favourites like WAMU), which `voice_play_pandora` ranks like the Pyrrha list and plays with `play_media` (`media_type: radio`); a playing Pandora station shows `media_content_id: pandora--…://radio/…`. The streaming test is Lyrion-only. "Show albums" needs the panel's screen (its popup queries LMS), so other devices are told to say "list albums by ...".
- **MA's "Various Artists" problem:** Music Assistant credits every album without an ALBUMARTIST tag to "Various Artists" (295 of 740 albums, e.g. Pink Floyd's *Meddle*; LMS falls back to the track artist and has only 21 real compilations). So "albums by an artist" on MA must search `media_type: [album, track]` (limit 500) and merge both with `albums_by` (album artist **or** track artist); searching albums alone finds ~half. Adding ALBUMARTIST tags to the files and rescanning MA would fix it at the source.
- **MA album titles:** MA moves edition suffixes into a separate `version` field ("Wish You Were Here" + "50th Anniversary Commemorative Edition"), and untagged albums can end up with identical titles (Pink Floyd's "The Dark Side Of The Moon - Live At Wembley 1974" is a second "The Dark Side Of The Moon", credited to Various Artists). So `pick_album` matches on name + version (`_full_name`), breaks ties in favour of a real album artist (not Various Artists, not found only through tracks), and the MA title search retries on the first three words when a long title finds nothing.
- Transport (skip, pause, stop, resume, current song) is `media_player.*` for both. The panel's Music page is selected only when `music.display` is set (`*show_music_page`).
- `input_text.last_album_search_ids` (max 255 chars) holds the last numbered album list: LMS ids, or `ma:` + Music Assistant library album numbers (`library://album/<n>`). "Play number N" refuses a list made on the other backend.
- `music_target` and the pickers return JSON; keep values strings/numbers (a JSON `true`/`null` makes HA keep the result as a plain string).
- **Fallback:** the LMS-only version is git tag `music-lms-only`. To go back: `git checkout music-lms-only -- voice_commands/music_*.yaml`, commit, push (the unused `custom_templates/music.jinja` can stay).
- **Never take the first search hit** (LMS or MA). Both searches are substring-based ("Dark Side of the Moon" also returns "Dark Side of the Moon Bounce"). Fetch many results and rank with `pick_album` / `pick_artist` in `music.jinja` (they read both result shapes): exact > starts with > contains, on normalized names (lowercase, punctuation stripped, leading "the" ignored), ties to the shortest.
- **Play album** (`voice_play_album_by_title`) is one automation for "play the album X" and "X by Y" (both sentences can match "X by Y"): artist-filtered search first (whole-word artist match), then the whole phrase as a title, then an exact title by anyone. It replies when nothing is found.
- **Pandora** (`voice_play_pandora`; Lyrion's Pyrrha plugin with 250 stations on `lms`, MA's library radio on `ma`) adds a sound-alike fallback (consonant skeleton) because STT misspells artist names ("Bob Sager" → "Bob Seger Radio"). It only plays existing stations.
- **Debugging voice failures:** the Assist pipeline debug log (websocket `assist_pipeline/pipeline_debug/list` / `get`) shows what STT heard and the reply; automation traces (`trace/list` / `trace/get`, last 5 runs only) show slots and variables. Ask the user to report failures promptly.
- **Testing without playing:** run an automation's action steps over the websocket `execute_script` command with a stubbed `trigger.slots` and `trigger.device_id` (picks the backend), dropping the play step (`call_method` / `music_assistant.play_media`) and the display-page `select_option`, and return the chosen item with `stop` + `response_variable`. `call_query` and `music_assistant.search` only read.

## ESPHome YAML Conventions

- **`name:`** under `esphome:` is required and must be **31 characters or fewer** (hostname limit)
- **`friendly_name:`** can be longer and appears in Home Assistant UI
- **`substitutions:`** define variables referenced as `${var}` or `$var` throughout the config
- **`!secret`** references pull values from `secrets.yaml` (WiFi credentials, API keys)
- Hardware files define chip-specific settings (`esp32:`, `psram:`, `i2c:`, `spi:`, `display:`, `touchscreen:`)
- LVGL pages use a grid layout system (`layout: 4x7`) where buttons specify `row`/`column` positions
- The root config's `substitutions:` block sets theming variables (`button_on_color`, `icon_font`, `text_font`, etc.) that button packages reference via `$var`

## ESP32-P4 Specifics

The Waveshare ESP32-P4 boards (the primary hardware being developed for) have unique requirements:
- Use `esp-idf` framework (not Arduino)
- Require `esp32_hosted:` section for the ESP32-C6 WiFi co-processor (the P4 has no native WiFi)
- The C6 runs its own esp-hosted firmware, updated separately from the P4. The root config has an `update:` entity (`platform: esp32_hosted`, `type: http`, ESPHome's esp32c6 manifest) that installs it from Home Assistant; it only offers versions <= the host esp_hosted library (2.12.13 with ESP-IDF 5.5.6). Factory C6 firmware is too old to answer the version RPC (`Response not received for Req_GetCoprocessorFwVersion`, version shown as "unknown"); after updating, boot logs `Coprocessor version: 2.12.13`. USB/JTAG only recovers the P4, not the C6 -- keep power stable during a C6 update.
- WiFi uses `fast_connect: false` (scan and pick the strongest AP) and `post_connect_roaming: false` (proactive roaming over esp32_hosted failed on the old C6 firmware; a real disconnect still rescans and joins the best AP)
- Need `psram:` configuration (hex mode, 200MHz)
- Need `esp_ldo:` for voltage regulation
- Use `mipi_dsi` display platform
- Require `enable_idf_experimental_features: true`

### Audio Pipeline (P4 7B board)

The hardware file sets up a multi-stage audio pipeline: `ES8311 DAC` + `ES7210 ADC` over I2C, with I2S bus for speaker/microphone data. The speaker chain is: `i2s_audio speaker` → `mixer` (announcement + media inputs) → `resampler` stages. A GPIO switch (`GPIO53`) controls the hardware amplifier. The `local/hardware/media_player-voice_assistant.yaml` package builds on these hardware primitives for voice assistant and media playback.

## Image Encoding for LVGL Displays

The LVGL display runs at **`color_depth: 16`** (RGB565) with **`byte_order: little_endian`**. This affects how images must be declared in ESPHome:

### Critical: byte_order must match LVGL

**ESPHome's image encoder defaults to big-endian**, but this LVGL display is configured for **little-endian**. If `byte_order` is not explicitly set on `image:` declarations, the pixel data will be byte-swapped, causing severe green/magenta color corruption.

Images use the **platform list format** (ESPHome 2026.7.0+; the old mapping format with `rgb565:` / `alpha_channel:` keys is removed in 2027.1.0). **Always set `byte_order: little_endian`** in each entry's `defaults:`:
```yaml
image:
  - platform: file
    defaults:
      type: rgb565
      transparency: alpha_channel
      byte_order: little_endian
    files:
      - file: path/to/image.png
        id: my_image
        resize: 100x100
```

`defaults:` applies **only to the `files:` of its own entry** -- it is not global. Every `image:` block in every package file must set `byte_order` itself. (In the old format a single `defaults:` leaked to all merged images, which masked missing settings.) SVG icons with flat colors may appear to work without it (the corruption is less visible on saturated colors), but photographic images will be severely corrupted.

**Never mix formats:** every `image:` block across all packages must be a list of `- platform:` entries. A mapping-shaped `image:` anywhere replaces the package-contributed images instead of merging, producing misleading `Couldn't find ID` errors in other files.

### Image type guidelines

- **SVG icons and graphics:** Use `type: rgb565` with `transparency: alpha_channel`.

- **Photographic or near-grayscale images (e.g., moon phases):** Use `type: rgb565` with `transparency: alpha_channel`, but **pre-convert the source to true grayscale** (R=G=B=luminance) in the RGBA PNG. This avoids the subtle green tint that RGB565's unequal 5-6-5 bit depth causes on warm-toned photos.
  - **Do NOT use `grayscale:` type** -- LVGL on this device does not render GRAYSCALE images (they appear invisible).
  - See `pages/images/Moon/generate_phases.py` for the conversion pattern.

- **Online/dynamic JPEG images (e.g., album art):** Use the `online_image` platform of `image:` with `type: RGB565` and `byte_order: little_endian`.
  ```yaml
  image:
    - platform: online_image
      url: "http://server/image.jpg"
      id: my_image
      format: JPEG
      type: RGB565
      byte_order: little_endian
      resize: 200x200
      update_interval: never
  ```

## Desktop Testing with SDL

Configs can be tested without hardware using the SDL display platform on Linux/macOS. Use `hardware/SDL-lvgl.yaml` as the hardware package. Requires `libsdl2-dev` installed. Run with `esphome run <sdl-config>.yaml` to open a simulated display window. Use `sensors/sensors_base-SDL.yaml` instead of `sensors_base.yaml` for SDL builds (no WiFi/CPU sensors).
