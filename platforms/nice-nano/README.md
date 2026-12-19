# nice!nano speaker receiver

This firmware receives EdgeTX audio from Anchor and decodes it to a
MAX98357A I²S amplifier. Install the **anchor-nice-nano-speaker** UF2
from the Anchor GitHub Actions build onto the nice!nano bootloader drive.
Use the matching Anchor firmware and the
[EdgeTX Headphones tool](https://github.com/Doncuppjr/edgetx/tree/main/docs/headphones).

| nice!nano pin | Amplifier |
| --- | --- |
| P0.17 | BCLK |
| P0.20 | LRC / WS |
| P0.22 | DIN |
| GND | GND |

Power the amplifier through its VIN pin with a suitable supply and a
common ground. The blue status LED pulses while advertising, pulses
faster during audio setup, and stays on when the receiver is ready.
The orange LED indicates charging.

The Mk3 stereo transport benchmark uses 32 kHz LC3 at 128 kbps with
7.5 ms audio frames. The receiver buffers 240 ms of stereo. Radio cues
use the existing ADPCM path and shorter playback buffer. The matching
LM20A Anchor build negotiates a 2.5 ms SCI minimum with Yacht.

From an initialized nRF Connect SDK 3.3.0 workspace, build the firmware
with `west build --no-sysbuild -b promicro_nrf52840/nrf52840/uf2
/path/to/anchor/platforms/nice-nano`. The output is `zephyr/zephyr.uf2`
in the build directory.

This is the separate programmable bench speaker receiver. Direct connections to commercial LE Audio headphones use a different transport and depend on the headset and matching firmware. The RIO phone path sends radio cue IDs and uses the phone's own audio output. [System hardware and build matrix](../../README.md)
