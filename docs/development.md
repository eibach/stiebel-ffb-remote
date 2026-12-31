# Development

## How the firmware is built up

| File in `firmware/` | Task |
|---|---|
| `src/main.cpp` | settings, user interface, screen, main loop |
| `include/ste_ffb.h` | builds a frame and turns it into carrier on/off times |
| `include/cc1101.h` | radio chip driver, transmit only |
| `include/button.h` | debouncing, click and hold |
| `include/power.h` | battery reading, deep sleep |
| `include/sound.h` | beeps |
| `include/pins.h`, `include/panel.h` | pins and display settings of the T-Embed |
| `include/local_config.h` | **private**: remote ID and temperature limit, see [setup.md](setup.md) |

To send, `main.cpp` calls `ste_ffb::transmit()`, which reports each on/off period to a callback. The callback
switches the carrier through the CC1101's GDO0 pin and waits until the period is over.

## Rules for changes

* Send only when the user asks for it: not at start, not on waking, no automatic repeats. Someone may be showering.
* Show "sent", never "applied": the heater doesn't answer.
* Never print or commit the remote ID.

## Tests

```sh
make test                              # needs g++ and Python 3
make decoder-test RTL_433=path/to/rtl_433   # needs the decoder below
```

`tests/test_ui.cpp` compiles the real `main.cpp` against the simulated hardware in `tests/stubs/`, operates the
knob, and decodes the radio pulses that come out. `decoder-test` generates radio recordings and lets rtl_433
decode them.

## Commands over USB

Open the serial port, for example with `pio device monitor`. Each command ends with a newline.

| Command | Effect |
|---|---|
| `s350` | **sends** 35.0 °C |
| `b` | battery details |
| `beep` | plays both beeps |
| `sleep` | sleeps for 10 seconds |

## Watching the radio with rtl_433

[rtl_433](https://github.com/merbanan/rtl_433) with an RTL-SDR stick shows what the remotes send. Our decoder is
not part of it, so add it to the source of version 23.11:

```sh
cd rtl_433
git checkout 23.11
git apply  path/to/stiebel-ffb-remote/decoder/register-in-rtl_433-23.11.patch
cp path/to/stiebel-ffb-remote/decoder/stiebel_eltron_ffb.c src/devices/
cmake -B build && cmake --build build
build/src/rtl_433 -f 433.92M
```

The output and any recordings contain the ID of the remote, so keep them private.

## Check for private data

`make check` searches all staged files and the whole git history for your remote ID, and refuses recordings and
compiled firmware. `make hooks` runs it before every commit and push. To protect more, such as the ID of your
original remote, list it in a file named `.private-ids`, which git ignores: one entry per line, either six hex
digits or plain text.
