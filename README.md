# Stiebel Eltron FFB remote on a LILYGO T-Embed CC1101

[![CI](https://github.com/eibach/stiebel-ffb-remote/actions/workflows/ci.yml/badge.svg)](https://github.com/eibach/stiebel-ffb-remote/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

A self-built radio remote control for older **Stiebel Eltron instantaneous water heaters**
(Durchlauferhitzer) that came with the 433 MHz remote **FFB** (Funk-Fernbedienung). It runs on a
ready-made **LILYGO T-Embed CC1101**: no soldering, and nothing in the heater is modified.

The heater learns it as an **additional remote with its own ID**, next to the original one. That way the
heater's scald protection between several remotes keeps working.

![Changing a preset, and the preset after saving](docs/images/screen.png)

*Left: changing preset M2. Right: saved, the next push sends it.*

## What you get

* **Two presets and a manual value**, all operated with the knob
* **Decoded radio protocol**, described in [docs/protocol.md](docs/protocol.md)
* **rtl_433 decoder**, to watch the remotes with an RTL-SDR stick
* Battery display, deep sleep after 30 s, a beep when something was sent
* A temperature limit of **43 °C** unless you deliberately raise it

## Operation

| Knob | Preset M1 / M2 selected | Manual selected |
|---|---|---|
| **turn** | select the next entry | select the next entry |
| **push** | **send** the preset | start adjusting |
| **hold** | start adjusting | start adjusting |

| Knob, while adjusting | Preset M1 / M2 | Manual |
|---|---|---|
| **turn** | change by 0.5 °C | change by 0.5 °C |
| **push** | save, *without* sending | save and **send** |
| **hold**, or wait 20 s | cancel | cancel |

One high beep means sent, two low beeps mean the radio failed. "Sent" is all the remote can know: the
heater never answers. When the remote sleeps, turn or push the knob to wake it. That doesn't send anything.

## Safety, please read

* **Hot water scalds.** Values above 43 °C are shown in red. The limit is `MAX_TENTHS` in your private
  `local_config.h`; the original remote goes up to 60 °C.
* **Use an ID of your own, never a copy of another remote's.** With a copied ID the heater can't tell the two
  apart, and its protection against someone else turning up the temperature while you shower is lost.
* **Registering a remote means opening the heater.** It is connected to mains voltage (often 400 V
  three-phase) and must only be opened by a qualified electrician.
* Don't use the device on USB power near a shower or bath.
* Keep the original remote as a backup.

## The remote ID is made up

Every remote has a 24-bit ID, which it sends with each command. An original remote has its own from the factory.
**This remote's ID is simply made up:** `tools/new_config.py` picks a random one for you. It is not issued by
Stiebel Eltron and not copied from another remote. That works because the heater accepts any remote that was
[registered](docs/setup.md#3-register-the-remote-with-the-heater) with it. We have tried this with one made-up ID,
so we can't promise that every value works.

The ID `12 34 56` in the documentation and tests is only an example and belongs to no real remote we know of.

## Your remote ID is private

Made up or not, once the heater knows the ID, it works like a key.

The protocol has no encryption and no rolling code. **Anyone who knows the ID of a registered remote and is in
radio range can change your water temperature.** So keep it secret:

* It is stored only in `firmware/include/local_config.h`, which git ignores.
* **Radio recordings, compiled firmware and `rtl_433` output contain it too.** Don't post them in issues.
* `make hooks` adds a check before every commit and push that searches for your ID in all common spellings.

This is also why this repository contains no original recordings.

## Tested with

| | |
|---|---|
| Remote | "FFB", 433.92 MHz, about 2002. The FFB 1 and FFB 2 probably use the same protocol, **untested** |
| Heater | one heater, on which registration, setting the temperature and the interlock with the original remote all work |
| Temperatures | recorded from the original remote: 30.0 to 40.0 °C in steps of 0.5. Higher values follow the same scheme but were **not** compared with the original |
| Not compatible | Mini-FFB (868 MHz) |

If it works with your heater, or doesn't, please open an issue with the model names, but without your ID.

## Quick start

You need a T-Embed CC1101 (433 MHz) and [PlatformIO](https://platformio.org/install/cli).

```sh
git clone https://github.com/eibach/stiebel-ffb-remote.git
cd stiebel-ffb-remote
make hooks                       # optional: protects your ID if you use git here
python3 tools/new_config.py      # writes local_config.h with a random ID of your own
pio run -d firmware -t upload
```

Then have the remote registered with the heater: [docs/setup.md](docs/setup.md).

## Repository layout

| Path | Contents |
|---|---|
| [`firmware/`](firmware) | PlatformIO project. Start reading at [`src/main.cpp`](firmware/src/main.cpp) (user interface) and [`include/ste_ffb.h`](firmware/include/ste_ffb.h) (protocol) |
| [`docs/`](docs) | [protocol](docs/protocol.md), [setup and registration](docs/setup.md), [development](docs/development.md) |
| [`decoder/`](decoder) | decoder for rtl_433 |
| [`tests/`](tests) | tests that run on a PC, with simulated hardware |
| [`tools/`](tools) | ID generator and the check for private data |

## License

[MIT](LICENSE), except `decoder/`, which is part of rtl_433 and under the
[GPL, version 2 or later](decoder/COPYING).

This is an independent project, not affiliated with or endorsed by Stiebel Eltron. The names are only used to
describe compatibility. Use at your own risk.
