# Third-party components

The firmware's own code is under the GNU General Public License, version 3 only (`LICENSE`). As an additional permission under section 7 of that licence, you may combine it with the binary libraries that Espressif ships for the ESP32 (Wi-Fi, PHY and the like) and pass on the result. It is built with, or includes, the following.

| Component | Used for | Licence |
|---|---|---|
| [LVGL](https://github.com/lvgl/lvgl) 9.2 | drawing the screen | MIT |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 7 | reading the printer's reports, the web interface | MIT |
| [PubSubClient](https://github.com/knolleary/pubsubclient) 2.8 | MQTT (a copy with one added check, in `lib/PubSubClient/`) | MIT, `lib/PubSubClient/LICENSE.txt` |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) 3.3.13 for the 5 inch board, 2.0.17 for the 4.3 inch board | Wi-Fi, TLS, web server, flash storage | LGPL-2.1 (with ESP-IDF, Apache-2.0) |
| IBM Plex Sans KR | Korean and Latin text (as bitmap fonts in `src/fonts/`) | SIL OFL 1.1, `licenses/OFL-IBMPlexSansKR.txt` |
| Space Grotesk | digits (bitmap fonts) | SIL OFL 1.1, `licenses/OFL-SpaceGrotesk.txt` |
| Material Symbols Rounded | icons (bitmap fonts) | Apache-2.0, `licenses/Apache-2.0-MaterialSymbols.txt` |
| Bambu Lab certificate authorities (`src/bambu_ca.h`) | checking that the device answering is a Bambu printer | the PEM files were taken from [Bambu Bar](https://github.com/rolottr/bambu-bar) (MIT, `licenses/MIT-BambuBar.txt`) |

LVGL and ArduinoJson are downloaded by PlatformIO when the project is built; they are not copied into this repository. PubSubClient is copied into `lib/PubSubClient/` because one check was added to it; `lib/PubSubClient/FUMETOWER_PATCH.md` says what changed.

How the printer is reached (port, user name, topics, the request for a full report) and how the exhaust fan is picked out of the air duct list follow what Bambu Bar documents and does. No code was copied from it: it is a macOS app written in Swift.

The Arduino core is under the LGPL. This firmware links to it; since the whole source is here, anyone can rebuild the firmware with a changed copy of the core.

Bambu Lab and X2D are names of Bambu Lab's products. This project is not affiliated with Bambu Lab.
