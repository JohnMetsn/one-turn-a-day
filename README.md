# One Turn a Day

A watchface for every Pebble, drawn for **Pebble Time 2** and **Pebble Round 2** first. A 24-hour dial in the spirit of vintage racing
chronographs: midnight at the top, noon at the bottom, and an hour hand that makes one turn a day.

![One Turn a Day on Pebble Time 2 and Pebble Round 2](store/reddit/one-turn-a-day.gif)

**Get it:** [Pebble app store](https://apps.repebble.com/4364d6f1ac7d46ee819d7228)

## What it does

- **A dial drawn for each screen:** a full rectangular one on Time 2, a round one on Round 2, and simpler ones for the
  smaller screens of the older watches.
- **Any dial colour.** Ten picks, or all 64 colours your Pebble can show. Black and white watches get a white or a black dial. Numerals and hands adapt to stay readable.
- **24 or 12 hours,** same design. The 24-hour dial can also have noon on top, so the hour hand follows the sun. Midnight can read 0 instead of 24.
- **A new colour every hour, day or week,** if you like, from any of the 64. The minute hand wipes the new colour in, and it waits until
  you look.
- **A backlight that suits the dial** (Time 2 only). The watch's own light is a cool white that turns warm dials pale,
  so the face balances it for each colour. You can turn that off.
- **Light when you look.** Raise your wrist in the dark and the backlight comes on, no shaking needed. It keeps to your watch's
  own backlight settings and stays off in Quiet Time and while you sleep. You can switch it off.
- **Two small dials, or three, your choice:** watch battery, phone battery, chance of rain, UV index, next event, minutes, date,
  temperature or steps. The left one starts as running seconds.
- **A third small dial** below the centre if you want one. It is off by default and takes the place of the words there. Without the date window it is as
  large as the other two and also takes the place of the numeral at the bottom.
  Pick the date there and you get a date window below the centre, which moves down while a hand would cover it.
- **Seconds your way:** on the left dial or as a long central hand, when you look, always, or never.
- **A date window** at the bottom of the dial, or below the centre.
- **Your own words on the dial.** Write what you like above and below the centre, keep the original words, or switch either
  of them off. Japanese, Cyrillic and other writing works too, in your phone's own font.

How to read it: the short hand points at the hour from 0 to 24, and the long hand shows minutes on the outer ring as usual.

## Battery

Hands and colours only animate when you look. A wrist raise is recognised from the accelerometer at 10 Hz, read in
batches of four, and one by one only for the moment your arm starts to rise. Seconds then run for 15 seconds at most and stop when you lower your arm. A second tick repaints only
the small dial: 6 ms on a real Time 2, against 21 ms for the whole face. Battery life in days isn't measured yet.

## Permissions

All optional, and only needed for the small dials you pick: Location (rain, UV, temperature), Calendar (next event) and
Health (steps). Weather, calendar and phone readings come from the Pebble app's plugins. The face makes no internet requests.

## Build

You need the Pebble SDK 4.44 or newer and pebble-tool 5.2 or newer.

```sh
pebble build
pebble install --emulator emery     # Pebble Time 2
pebble install --emulator gabbro    # Pebble Round 2
pebble install --emulator flint     # Pebble 2 Duo; also aplite, basalt, chalk, diorite
```

- `tools/bake.py` draws the dials and the small dials into `resources/data` (needs Pillow).
- `tools/make_glyphs.py` takes the outlines of the lettering into `tools/glyphs.json`. The settings page draws your own words
  with them and sends the pixels to the watch.
- `tools/make_config.py` builds `config.html` from `tools/config.template.html`. Edit the template, not the result.
- `SELFTEST=1 pebble build` checks that every partial repaint matches a full one. `PROFILE=1` logs paint times.
- `CAPTURE=1` builds the version that `tools/capture.py` and `tools/make_media.py` use for the pictures and the film.

## Tested on

Real watches: Pebble Time 2 and Pebble 2 Duo. Everything else (Pebble Round 2, Pebble, Pebble Steel, Pebble Time, Time
Steel, Time Round and Pebble 2) has only been tested in the emulator so far. If something looks wrong on yours, please open
an issue.

The original Pebble and Pebble Steel can't count steps, so that small dial isn't offered there. On the watches from before
Pebble 2 Duo, the seconds start when you raise your wrist, not when the backlight comes on.

## License

Code: MIT, see `LICENSE`. Fonts: Inter and Shippori Mincho B1 under the SIL Open Font License 1.1, see
`resources/fonts/OFL-*.txt` and `fonts-src/OFL-*.txt`.

It's a hobby project. If you enjoy it and feel like buying me a coffee: https://ko-fi.com/U1O02AUNZB
