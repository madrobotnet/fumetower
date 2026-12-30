#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 madrobotnet
# Builds and runs the PC tests (from the firmware folder: sh test/run.sh).
# Needs g++ and ArduinoJson, which PlatformIO downloads on the first `pio run`.
set -e
AJ=.pio/libdeps/esp32-8048S043C/ArduinoJson/src
mkdir -p test/build
g++ -std=c++17 -Wall -Wextra -O1 -I"$AJ" test/test_host.cpp src/printer_state.cpp src/fan_policy.cpp -o test/build/test_host
./test/build/test_host

# The stalled-fan watch.
g++ -std=c++17 -Wall -Wextra -O1 test/test_fan_watch.cpp src/fan_watch.cpp -o test/build/test_fan_watch
./test/build/test_fan_watch

# The watch over the program's own parts.
g++ -std=c++17 -Wall -Wextra -O1 test/test_alive.cpp -o test/build/test_alive
./test/build/test_alive

# Damaged and hostile reports against the report reader.
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$AJ" test/test_fuzz.cpp src/printer_state.cpp -o test/build/test_fuzz
./test/build/test_fuzz

# The settings page's login rules.
g++ -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined test/test_auth.cpp src/auth_core.cpp -o test/build/test_auth
./test/build/test_auth

# The MQTT library as the firmware uses it, with the address sanitizer watching for writes out of bounds.
g++ -std=c++17 -O1 -g -fsanitize=address -Itest/shim -Ilib/PubSubClient/src \
  test/test_mqtt.cpp lib/PubSubClient/src/PubSubClient.cpp -o test/build/test_mqtt
./test/build/test_mqtt

# The reader of printer announcements, against damaged and hostile packets.
g++ -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined test/test_discovery.cpp src/discovery_parse.cpp -o test/build/test_discovery
./test/build/test_discovery

# What is accepted as new firmware, and when it counts as working.
g++ -std=c++17 -Wall -Wextra -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -isystem "$AJ" test/test_update.cpp src/update_rules.cpp -o test/build/test_update
./test/build/test_update

# The clock's arithmetic against this computer's time zone database.
python3 test/test_clock.py

# Every character of the screen texts must be in the fonts that draw them.
python3 tools/check_fonts.py
