# MatrixClock

A custom ESP32-S3 firmware for a 64×64 RGB LED matrix desk clock with a round rotary touchscreen menu, WiFi/NTP time sync, configurable idle power management, and a built-in captive-portal web UI.

Originally inspired by [jnthas/clockwise](https://github.com/jnthas/clockwise).

---

## Target Hardware

Built specifically for the **[Makerfabs MaTouch 1.28" Toolset with RGB LED Matrix](https://www.makerfabs.com/matouch-1-28-toolset-rgb-led-matrix.html)**:

- **MCU:** ESP32-S3 (dual-core, 16 MB Flash, OPI PSRAM, USB CDC; built via PlatformIO `esp32-s3-devkitc-1` target)
- **LED Matrix:** 64×64 HUB75 RGB LED matrix panel driven via I2S DMA
- **Menu Display:** 1.28" 240×240 round IPS TFT (`GC9A01` over SPI) with LVGL UI
- **Input:** Capacitive touchscreen (`CST816S` over I2C) + quadrature rotary encoder dial with push button (`BUTTON_PIN` GPIO 17)
- **RTC:** `PCF8563` real-time clock over shared I2C bus (keeps time offline between NTP syncs)

---

## Controls & Features

- **Boot Screen:** While the clock starts up, the round display shows a spinner and the current step (`Connecting to WiFi...`, `Syncing time...`, `Fetching joke...`). It fades to the face menu when the clock is ready. Dial turns made during startup are ignored.
- **Switch Clock Faces:** Turn the rotary dial to cycle through enabled faces on the round menu screen. Your last selected face is saved to NVS and restored on boot.
- **Adjust Matrix Brightness:** Swipe left on the round touchscreen to open the brightness arc, then turn the rotary dial (`0–100%`). Swipe back to return to the face menu.
- **Idle Dim & Sleep:** Automatically dims the LED matrix after the configured dim timeout (default 5 min) and turns both displays off after the sleep timeout (default 15 min). Touching the screen or turning the dial wakes the clock without accidentally changing the active face.
- **WiFi & Web Settings Portal:** Selecting **Settings** starts a temporary WiFi access point (`MatrixClock-Setup` at `http://192.168.4.1`) with a tabbed web UI to configure:
  - **WiFi:** Scan nearby networks and save/test home WiFi credentials for NTP sync.
  - **Display:** Rotate the round menu dial and 64×64 LED matrix independently (`0° / 90° / 180° / 270°`), set idle dim/off timeouts (`1–720 min`), and tune HUB75 LED matrix signal & timing (`Clock Phase`, `Latch Blanking 1–4`, `Clock Speed 5 / 6.4 / 8 / 10 / 16 / 20 MHz`, `GPIO Drive Strength 5–40 mA`, and `Color Depth 5–8 bit`, with a one-click reboot button when changed).
  - **Time:** Choose time zone and DST (with live NTP sync).
  - **Messages:** Customize the custom message face's menu label, header/footer text, and rotating sayings list.
  - **Magic 8 Ball:** Configure the answer display duration (`3–120 s`, default `13 s`) and add, edit, remove, or reset custom answers (up to 40) for the Magic 8 Ball face.
  - **Days Until:** The events the Days Until face counts down to (up to 30), one row each: the name, the date (`Dec 25 · every year`), the count (green while it's on the clock) and an **X** to delete it, as on the Messages tab. Tap a row to edit its name, date, **Every year**, **Active** and **Show** (Always, On the day only, 1 week to 90 days before, or a custom number of days). It starts with nine holidays; **Reset Defaults** replaces the list with just those. Nothing changes until you press **Save Days Until**. One-time events switch themselves off the day after they happen and stay in the list as Past: give one a new date (next year's last day of school, say) and it switches back on. The tab also says whether the face is in the dial menu today and why.
  - **Faces:** Show or hide individual clock faces from the rotary menu (`Settings` is always enabled).
  - **Demo Mode:** Enable back-to-back animation showcases (5 s apart) for **Aquarium**, **Haunted House**, **Christmas**, **Snoopy**, and **Dandy's World**.
  - **Diagnostics:** the Diagnostics tab shows how many times the clock has restarted on its own (crash, watchdog or brownout), the last one's cause, roughly when it happened, how long the clock had been running and its free memory just before, plus current uptime and memory. The history is kept in NVS, so it survives a power cycle; **Clear History** resets it. `http://192.168.4.1/diag` returns the same as JSON, plus each task's minimum free stack.

---

## Clock Faces

| Menu Name | Description |
| --- | --- |
| **Mario** | Classic Super Mario pixel-art scene where Mario jumps to hit the hour and minute `?` blocks on time updates. |
| **Pacman** | Expanded Pac-Man maze with two ghosts, power pellets with invincibility flashing, death/respawn animations, and a blinking colon clock. |
| **Pokedex** | Pokédex-styled display featuring rotating Pokémon pixel sprites alongside the current time. |
| **Maple** | Animated cat (*Maple*) walking across the scene under a large 12-hour `HH:MM AM/PM` readout. |
| **Messages** | Scrolling custom encouragements/messages with customizable menu name, top/bottom text, and sayings via the web UI. |
| **Stars** | Warp-speed starfield animation radiating from the center of the 64×64 matrix. |
| **Pipes** | Classic 1990s 3D Pipes-inspired animation with colorful turning pipes, spherical joints, and occasional teapots. |
| **Analog** | 64×64 analog watch dial with numbered hours and color-coded hour, minute, and second hands. |
| **Matrix** | Falling green Matrix digital rain with randomized columns, speeds, trail lengths, and glyph flicker. |
| **Invaders** | Autonomous Space Invaders arcade battle with an accelerating alien fleet, destructible bunkers, AI ship dodging/shooting, mystery UFO, and bottom time bar. |
| **Joke** | Daily kid-friendly joke scroller fetched over WiFi (with non-blocking background fetch and offline fallback jokes) plus a lower-left clock. |
| **Hourglass** | Three graduated hourglasses (widest **Day**, medium **Hour**, slimmest **Minute**) with grain-conserving sand physics, falling sand streams, and lower-left `HH:MM AM/PM` time. |
| **Aquarium** | Animated fish tank with a dim deep-blue water gradient, sandy bottom, swaying seaweed, a treasure chest that opens on the minute releasing bubbles, 5 boids schooling fish (1 larger, 4 smaller), alternating surface boats at `:30` (even hours: red-and-white fishing boat dropping a 30s baited line the fish avoid; odd hours: navy-and-yellow salvage dive boat lowering a vintage brass-helmet diver to inspect the treasure chest, tug his rope, and kick his legs while hoisted back up), scheduled cameos (crab & jellyfish every 2 min, manta ray every 10 min and shark every 20 min with a 3-minute buffer between them, yellow submarine on the hour), and lower-left white time. |
| **Haunted House** | Moonlit Victorian haunted house with a real-time astronomical moon phase, pointed turret, smoking chimney, flickering candlelit windows, a two-gravestone graveyard with drifting mist on the right, and scheduled spooky appearances (bats every 25–45s, perching raven every 2m ± 15s, goblin every 5m ± 30s, howling hellhound every 10m ± 60s, broom-riding witch every 15m ± 60s, walking skeleton every 20m ± 60s, rising graveyard ghost every 25m ± 60s, grave-rising zombie every 30m ± 60s, shoulder-height trick-or-treaters every 45m ± 60s, hourly lightning, giant spider every 1h 30m ± 60s, and the 3 upper windows morphing into a giant looking eye every other hour that scares the skeleton away) plus lower-left white time. |
| **Christmas** | Cozy fireplace living room with a twinkling Christmas tree and presents on the left, a crackling brick fireplace with garland, stockings, and an Elf on the Shelf (who waves to Santa, the snowman, and the gingerbread man, hides in the stocking from the Grinch, and sneaks down for `:45` rug mischief), and a snowy night window featuring Rudolph peeking in every other hour during Santa's visit plus random cameos (dancing snowman that makes active indoor characters pause and watch, carolers with a lantern and floating musical notes, shimmering Northern Lights with a shooting star). On the hour, Santa's sleigh passes and 10 seconds later the fire goes out, the fireplace expands, Santa comes down to leave a gift, and climbs back up; at `:15` excited kids jump by the tree; at `:30` the Grinch steals the gift; plus random indoor visits from Maple the Cat and a marching Gingerbread Man. |
| **Snoopy** | Snoopy naps belly-up on the roof of his classic side-profile red doghouse (long black ear hanging over the red planks, upturned black nose, floating Z's) in an open grassy backyard, with a sky that follows the time of day (pitch black 8pm–7am with twinkling stars, real-time astronomical moon phase, and fireflies; pink-and-gold sunrise 7–10am with a faint setting moon; bright midday 10am–4pm as the sun sweeps in a wide arc across the upper sky; low golden sun 4–6pm; purple-orange sunset 6–8pm with a faint rising moon). Whenever he's awake he stands and walks upright on two flat feet. During the day (7am–8pm), neighborhood kids wander in every 15–30 minutes (first visit 2–5 minutes after selection): **Charlie Brown** (yellow zigzag shirt) who looks up and sighs, **Sally Brown** (blond curls, pink bow and pink dress) who bangs on the doghouse until it shakes, **Linus Van Pelt** (red-and-black striped shirt, dragging his blue security blanket), **Lucy Van Pelt** (black bob, blue dress) in two separate interactions — one where a smitten Snoopy sneaks up and plants a slobbery kiss on her cheek so she jumps in horror screaming `BLEAH` about dog germs and runs away while he stands unfazed, and another where she arrives with a rare smile, pats his head, and kneels down for a full hug while he lays his head on her shoulder — **Pig-Pen** (messy dusty hair, smudged overalls, and swirling dust cloud) whose dust wakes him, **Schroeder** (blond hair, purple-and-black striped shirt) who hauls a baby grand toy piano out from behind the doghouse and plays until Snoopy dances, **Lucy & Charlie Brown's football gag** (Lucy sets down a football, pulls it away just as Charlie charges in to kick so he flips up onto his back while she walks off, then Charlie gets up and trudges off the opposite side), **Peppermint Patty & Marcie** walking past together (Peppermint Patty leading in her green striped shirt with glasses-wearing Marcie following right behind), and (Dec 1–Mar 10) **Peppermint Patty** (shaggy brown hair, freckles, green striped shirt, ice skates) who takes him ice skating. Every day at **noon** (while selected), **Woodstock** chirps him awake, he puts on his flying helmet, goggles and scarf, and the doghouse lifts off for an hour-long dogfight with the **Red Baron's** crimson triplane; at **1:00 pm** it fades into a ~10-second dream bubble over the sleeping Snoopy before fading back to the yard. Kids sometimes arrive in pairs (Charlie Brown & Sally, or Linus & Lucy), stray animals pass by every 10–20 minutes (squirrel scurrying across the grass, cat he barks at, butterfly landing on his upturned nose), and at random daytime times **Woodstock** wakes Snoopy to pull out his vintage **typewriter** on the roof, type a story, and fetch **Charlie Brown**, **Linus**, or **Lucy** to read the page (Charlie Brown and Linus love it and celebrate with Snoopy and Woodstock, while Lucy hates it and rips the story into flying paper scraps). At 7am on October 1 and December 1 he goes around behind the doghouse to put up a glowing jack-o'-lantern (October) or rooftop string lights (December) for the month. Snoopy eats three meals a day—**Breakfast** at `8:00am`, **Lunch** at `1:00pm` (right after the 1pm dream reveal, or right after Joe Cool if 1pm is today's school hour), and **Dinner** at `6:00pm`—where Charlie Brown brings out his heaped red dog dish, Snoopy hops down for his happy suppertime dance, gobbles up the meal, stashes the empty bowl behind his doghouse, and hops back on top to sleep. For 2 minutes at the top of `8–11am` and `2–7pm` he has short daydreams (astronaut rocket doghouse, deep-sea diver, cowboy, or racecar; at `8am` and `6pm` they begin right after he finishes eating); at one random school-session hour per day (`9am–4pm`, excluding noon), instead of that hour's short daydream, Snoopy walks into his doghouse, emerges in his **Joe Cool** sunglasses and red sweater, and walks to the schoolhouse as the neighborhood scrolls past—spending 5 minutes leaning by the lockers trying (and failing) to get the attention of visiting Peanuts kids as they open/close lockers and walk through the hall, before getting thrown back outside, tucking the outfit back into his fur, walking home, and hopping back onto his doghouse to sleep. With **Demo Mode** (Settings → Demo Mode → Snoopy) it cycles through every animation back to back (starting with the Flying Ace vs. Red Baron, Joe Cool's school trip, all three meals, and all three typewriter story reactions) using the shared 5-second Demo Mode pacing. |
| **Days Until** | Counts down to the events on Settings → Days Until, soonest first. Each one scrolls by as `Christmas Day: 15 days` (the name in a rotating color, the count in white, `Today!` in yellow, `Tomorrow!` the day before). Events alternate between two rows in a staircase: each starts under the last 3 characters of the one before. `Days Until` across the top, time bottom-left and date bottom-right. The defaults are New Year's Day, Valentine's Day, St. Patrick's Day, Earth Day, Cinco de Mayo, World Environment Day, Independence Day, Halloween and Christmas Day, all every year. The face leaves the dial menu on days when no active event is inside its show window. If it's on screen when that happens, it shows `Nothing coming up` until you turn away. Until the clock knows the date, it shows `Waiting for time`. |
| **Dandy's World** | Gardenview Elevator showcase featuring sliding brushed-steel doors, floor-travel chevrons, 9 floor-progress LEDs in the header, and high-contrast pixel art for 9 Toons (**Dandy**, **Astro**, **Pebble**, **Shelly**, **Sprout**, **Vee**, **Gourdy**, **Bassie**, and **Bobette**) advancing each minute. Each Toon has signature idle micro-animations and rotates through **3 distinct buddy interactions** (27 total) with stepping mini buddies, emote bubbles, and in-game props (Dandy's Shop counter & Tapes/Medkits/Speed Candy, Astro's levitating *Nap Time* stamina refill & Stealth Cloak, Pebble's sniffing/*Speak!* bark/Zoomies, Shelly's Ichor Machine cranking/*Inspiration*/fossil show-and-tell, Sprout's *Baked with Love* cupcake/Bandage heal, Vee's *Mic Check* sonar/Game Show Quiz/*Camera*, Gourdy's pumpkin disguise/lantern/candy bucket, Bassie's *Item Drop* Easter egg/Bandage/petal twirl, and Bobette's *Festive Aura* gift box/snowball/ornament). Includes an hourly **Dandy's Shop Intermission Party** with 3 cheering buddies and raining Tapes, cozy **Blackout** glow floors at `:15`/`:30`/`:45`, seasonal spotlight tie-ins (Gourdy in October, Bobette in December, Bassie in March–April), **October 29 Birthday Mode** (`B-DAY!` with party hats and 9 unique birthday animations), bottom time/date pills, and **Demo Mode** (Settings → Demo Mode → Dandy's World). |
| **Magic 8 Ball** | Classic glossy 3D-shaded Magic 8 Ball with a `PRESS TO SHAKE` prompt overlay and bottom time/date pills. Pressing in the rotary encoder dial hides the prompt, shakes the ball with swirling indigo liquid and bubbles, and raises a floating royal-blue triangle die revealing one of the 20 classic answers (or custom answers configured in Settings → Magic 8 Ball). After the configured display time (default 13 s), the ball rolls smoothly back to the `"8"` face from a random direction and brings back the `PRESS TO SHAKE` prompt 5 seconds later. |
| **Settings** | Launches the `MatrixClock-Setup` WiFi AP and captive-portal web server for device configuration. |

---

## Building & Flashing

This repository is configured for **PlatformIO** (see [`platformio.ini`](platformio.ini)):

```bash
# Build firmware
pio run

# Build and upload to the MaTouch ESP32-S3
pio run -t upload

# Open serial monitor (115200 baud)
pio device monitor
```

### Key Dependencies (`platformio.ini`)
- `platform = espressif32@6.5.0` (`board = esp32-s3-devkitc-1`)
- `ESP32 HUB75 LED MATRIX PANEL DMA Display @ 3.0.11`
- `Arduino_GFX @ v1.3.1`
- `Adafruit GFX Library @ 1.11.11`
- `RTClib @ 2.1.4`
- `lvgl @ v8.3.11`

---

## Project Structure

```text
Clock/
  Clock.ino                  # Entry point (delegates to ClockApp FreeRTOS tasks)
  src/
    app/                     # ClockApp (FreeRTOS tasks, encoder, power state, LVGL glue)
    clockfaces/              # All 20 clock face implementations + shared drawing helpers
    core/                    # ClockfaceRegistry, CWDateTime, WifiConfig (NVS/NTP), EventBus, Countdowns (Days Until dates)
    hardware/                # Pin configuration, shared I2C mutex, CST816S touch driver
    fonts/ & sprites/        # Bitmap fonts and pixel-art sprites
lib/ui/                      # SquareLine Studio LVGL screens for the 1.28" round TFT
```
