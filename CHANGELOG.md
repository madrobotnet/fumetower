# Changelog

## Print profiles on MakerWorld

- Each tower now has a main profile that is one complete tower: the body with the inlet on the right and, for the active towers, the cap for a 100 mm hose.
- The bodies for the other inlet sides and the 150 mm cap of the XL active are in separate profiles marked Parts. The parts themselves have not changed.

## Installer page

- The firmware can be installed from the browser: connect the 5 inch board over USB, open https://madrobotnet.github.io/fumetower/ in Chrome or Edge and press the button. The page always has the firmware of the latest release.

## Assembly manuals

- Active towers: step 4 installs the firmware from the installer page. The last page says how the tower updates over Wi-Fi.
- Active towers: the first check in step 9 says to unplug the adapter before the converter's wires are redone.
- FumeTower XL Active: step 5 says how to take the board out later. The fan and the outlet cap can stay on.
- All manuals: clearer wording. The step that comes first is named first when the socket is tied down and when the drawer goes in.

## Firmware 0.8.1

- No question about new firmware, and no installation, for as long as the air of a print is being cleared, also in manual mode and while the tower follows the printer's exhaust fan.

## Firmware 0.8.0

- The tower updates its firmware over Wi-Fi. Once a day it looks at the latest release here, and its screen asks before anything is installed. The look can be switched off on the web page.
- A firmware file can be sent on the web page. It is installed after a tap on the tower's screen.
- A new version that does not start properly is taken back: the tower returns to the version before and says so.
- To get from 0.7.2 to 0.8.0, flash the board once over USB (`pio run -e jc8048w550 -t upload`; settings are kept).

## Version 1.0 (2026-12-30)

First release.

- Towers: FumeTower and FumeTower XL, each active and passive. The print files are on [MakerWorld](https://makerworld.com/en/models/3969940).
- Firmware 0.7.2 for the active towers: it follows the printer's exhaust fan, counts the hours of the carbon and warns when the fan stops.
- Assembly manuals for all four towers, in English and Korean.
- Parts list with links, in English and Korean.
