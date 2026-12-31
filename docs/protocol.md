# Radio protocol of the Stiebel Eltron FFB

Found out by recording an original remote with an RTL-SDR stick while stepping it from 30.0 to 40.0 °C.
All byte examples here use the made-up ID `12 34 56`.

## Signal

| | |
|---|---|
| Frequency | 433.92 MHz |
| Modulation | OOK: the carrier is switched on and off |
| Line code | Manchester, half-bit about 980 µs |
| Bit 0 | carrier on, then off |
| Bit 1 | carrier off, then on |
| Direction | remote to heater only, the heater never answers |

## Transmission

The remote sends the same frame three times:

```text
 on ┌────────┐         ┌─────────┐         ┌─────────┐         ┌─────────┐
    │  wake  │         │ frame 1 │         │ frame 2 │         │ frame 3 │
off ┘        └─────────┘         └─────────┘         └─────────┘         └─────────
     10.82 ms  8.79 ms   96 ms     8.79 ms             8.79 ms
```

A whole transmission takes about 0.33 s.

## Frame

One start bit (always 0), then 6 bytes. **Each byte is sent with its least significant bit first.**

| Byte | Meaning |
|---|---|
| 0, 1 | temperature × 10, high byte first |
| 2, 3, 4 | ID of the remote |
| 5 | CRC-8 of bytes 0 to 4: polynomial `0x49`, initial value 0, not reflected |

Example, 38.0 °C:

```text
38.0 × 10 = 380 = 0x017C

01 7c   12 34 56   f1
└─┬─┘   └──┬───┘   └┬┘
 temp      ID      CRC
```

The frame contains the temperature itself, not "up" or "down". There is no counter and no encryption, so the
same temperature always gives the same frame. That is why the ID [must stay private](../README.md#your-remote-id-is-private).

## Behaviour of the original remote

* Range 30.0 to 60.0 °C in steps of 0.5 °C.
* A memory button sends immediately. The up and down buttons send when released.

## Behaviour of the heater

From the FFB 1 / FFB 2 manual:

* It accepts up to six remotes and has to learn each ID once, see [setup.md](setup.md).
* **Interlock:** the remote that sends first has priority until two minutes after the water stops. Meanwhile
  the others can only lower the temperature. Once it is at 43 °C or below, no remote can raise it above 43 °C
  for the rest of that draw.

Confirmed on our heater: it learned a made-up ID, and the interlock with the original remote works.

## Still unknown

* Whether the original sends anything else, for example when its battery is low.
* Frames of an original remote above 40.0 °C. From 51.2 °C on, byte 0 changes from `01` to `02`, which was
  never seen in a recording.
* Whether the heater accepts every possible ID.
