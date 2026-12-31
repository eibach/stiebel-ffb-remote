# Setup

## 1. Create your configuration

```sh
python3 tools/new_config.py
```

This writes `firmware/include/local_config.h` with a random ID. The tool never overwrites the file, because a
new ID would have to be registered again. Keep a private backup of it.

`MAX_TENTHS` in that file is the highest temperature the remote can send, 430 (43.0 °C) unless you change it.

## 2. Flash

Connect the T-Embed by USB, then:

```sh
pio run -d firmware -t upload
```

If the port doesn't show up, the device is asleep: push the knob. If the upload doesn't start, hold the knob,
press reset, release the knob and try again.

This replaces LILYGO's firmware. They publish it in their
[repository](https://github.com/Xinyuan-LilyGO/T-Embed-CC1101) if you want it back.

## 3. Register the remote with the heater

> **Danger:** the heater is open and live during this step. Only a qualified electrician may do it.

The heater ignores remotes it doesn't know. The steps follow the FFB 1 / FFB 2 manual, so check the one for your
model:

1. Wake the T-Embed and select M1.
2. The electrician presses the learn button on the radio receiver module inside the heater. Its LED lights up
   for 30 seconds.
3. Push the knob to send. The LED blinks several times and goes out: the ID is learned.
4. Send a different temperature. **Two blinks** mean it works, one blink means repeat the registration.
5. Check that the original remote still works.

The heater remembers six remotes, and new ones push out old ones. So don't register one ID after the other
just to try things.

## 4. Check the interlock

Do this without anybody using the shower:

1. Let the water run and set 38 °C with the original remote.
2. Try to set 39 °C with the T-Embed. The heater should refuse.

If it accepts, both remotes probably use the same ID.

## Problems

| Symptom | Likely reason |
|---|---|
| Build stops: `local_config.h: No such file` | step 1 is missing |
| Screen says "CC1101 not found" | the radio chip doesn't answer. Is it the T-Embed version *with* CC1101? |
| "sent", but the heater doesn't react | not registered yet, blocked by the interlock (wait two minutes after the water stops), or too far away |
