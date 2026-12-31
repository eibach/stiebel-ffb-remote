// Settings that are private to one device. Don't edit this file. Run
//   python3 tools/new_config.py
// It writes local_config.h with a random remote ID. Git ignores that file.
#pragma once
#include <stdint.h>

// The code by which the heater recognises this remote. Treat it like a key: whoever
// knows it and is in radio range can change the water temperature. Don't use the ID
// of another remote, or the heater's scald protection can't tell the two apart.
static constexpr uint8_t REMOTE_ID[3] = {0x00, 0x00, 0x00};

// Highest temperature that can be sent, in 0.1 C. The original remote goes up to
// 600 (60.0 C). Water above 43 C can scald: only raise this if you really need it.
static constexpr int MAX_TENTHS = 430;
