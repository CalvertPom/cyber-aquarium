# Third-party software

The original CyberAquarium application source and documentation are MIT licensed.
Third-party code and compiled dependencies retain their own licenses.

- Firmware links Adafruit GFX 1.13.0 (BSD), Adafruit ST7735/ST7789 1.12.0 (MIT) and Adafruit BusIO 1.17.4 (MIT).
- Arduino-ESP32 3.2.1 is LGPL-2.1-or-later. ESP-IDF components and bundled radio/runtime libraries have their respective licenses. No modified Arduino core or Adafruit library is used; the complete application source and pinned build instructions are provided so the firmware can be rebuilt and relinked.
- The optional web installer loads ESP Web Tools 10.5.2, Apache-2.0, from unpkg. It is not embedded in the offline aquarium console page.
- `esptool.exe` bundled in the Windows one-click package is distributed by Espressif under GPL-2.0-or-later, used solely as an external flashing tool; it is not linked into the firmware.

Upstream source and license references:

- https://github.com/adafruit/Adafruit-GFX-Library/tree/1.13.0
- https://github.com/adafruit/Adafruit-ST7735-Library/tree/1.12.0
- https://github.com/adafruit/Adafruit_BusIO/tree/1.17.4
- https://github.com/espressif/arduino-esp32/tree/3.2.1
- https://github.com/espressif/esp-idf
- https://github.com/esphome/esp-web-tools/tree/10.5.2
- https://github.com/espressif/esptool

This project is an independent implementation of a small hologram-style aquarium. Fish sprites are pre-rendered from AI-generated reference artwork created for this project; the repository does not contain other creators' original firmware, sprites, UI assets, or screenshots of their work.
