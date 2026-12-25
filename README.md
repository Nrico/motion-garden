![Motion Garden: the board you move, and the phone page that makes the sound](images/hero.png)

# Motion Garden

A musical instrument the size of a matchbook. Move a LOLIN S3 Mini Pro to shape the note, and your phone makes the sound.

**You need a phone (or a computer) to hear it.** The board has a motion sensor but no speaker. It sends how you move it to a page in the phone's browser, and the page makes the sound. The page is also where you choose the voice, key and scale, and save four sounds of your own. There's no app to install and no internet needed. Without a phone, the board still draws your movement on its screen, but it's silent.

### [Try it and install it](https://nrico.github.io/motion-garden/)

The page runs the real phone screen with sound, next to a board you can tilt with the mouse. Installing needs Chrome or Edge on a computer.

## Play it

| What you do | What you hear on the phone |
|---|---|
| Tilt left or right | The note goes down or up, always in the key you chose |
| Lean forward or back | The sound gets darker or brighter |
| Turn or shake it | Vibrato, texture and life |
| Hold the left button | The note plays for as long as you hold it |

| Button | Tap | Hold |
|---|---|---|
| **Left** | | Play a note |
| **Middle** | Next voice | Set the way you're holding it as the center |
| **Right** | Lock the note, so you can shape its sound freely | Gesture mode, where movement alone plays |

Twelve voices: Drone, Glass, Wind, Bell, Flute, Pluck, Marimba, Reed, Choir, Warm Reed, Hollow Reed and Air Reed.

## Connect your phone

1. **Join the board's Wi-Fi.** The network is `Motion-Garden` and the password is `motion123`. If the phone says there's no internet, stay connected.
2. **Open the page.** Type `192.168.4.1` in the phone's browser.
3. **Tap Start audio.** Turn off Silent Mode on an iPhone. For headphones, pair them with the phone.

Up to four phones or computers can join. Every board uses the same password, so treat it as an open instrument, not a private one. To change it, edit `WiFi.softAP` in `src/main.cpp`.

**With a music app:** the board also sends MIDI over Bluetooth as **Motion Garden MIDI**. Movement arrives as controls 1, 11, 16, 20 and 74. It sends controls, not notes, and hasn't been tried with many apps yet.

## The board

It runs on the LOLIN S3 Mini Pro, a small ESP32-S3 board with its own screen, three buttons, a light, a motion sensor and an infrared transmitter. There's nothing to wire. The maker has a page with [specs and pins](https://www.wemos.cc/en/latest/s3/s3_mini_pro.html), a [schematic](https://www.wemos.cc/en/latest/_static/files/sch_s3_mini_pro_v1.0.0.pdf) and [dimensions](https://www.wemos.cc/en/latest/_static/files/dim_s3_mini_pro_v1.0.0.pdf).

**Where to buy it:** [LOLIN on AliExpress](https://www.aliexpress.com/item/3256807173247391.html) (the maker's own "Buy it" link), [Bits4Bots on Tindie](https://www.tindie.com/products/bits4bots/s3-mini-pro-v100-lolin-wifi-bluetooth-iot/) or [HiTechChain](https://hitechchain.se/en/startsida/s3-mini-pro-v100-lolin-wifi-bluetooth-iot-board-based-esp32-s3fh4r2-tft-imu) in Sweden.

## Put it on your board

1. Plug the board into a computer with a USB-C cable that carries data. [Open the installer](https://nrico.github.io/motion-garden/) in Chrome or Edge and press **Install**.
2. Choose **USB JTAG/serial debug unit** in the browser's list and press **Connect**. The install takes about a minute.
3. Rings on the screen follow your movement. Hold the board still for the first second, while it finds its center. If the board shows a test card first, press any button on it while the card has **no red edge**.

These boards are sold with more than one kind of screen, and they look alike. The kind Motion Garden was made on is recognized by itself. On any other you get test cards, and the wrong ones are black, scrambled or have a thin red edge. The board remembers your choice. To choose again, hold the right button while you plug the board in. Only the first kind has been tried on a real board with this project, so if none of the cards looks right, please open an issue.

Installing replaces whatever is on the board now. The page checks that it's the right kind of board first, and asks before replacing anything it doesn't recognize.

| If this happens | Do this |
|---|---|
| The board isn't in the list | Try another cable. Then unplug the board, hold the **left button** while you plug it back in, let go and press Install again. Afterwards, unplug it and plug it in once more. |
| "Another program is using the board" | Close any serial monitor or other tab that's connected to it. |
| The install stopped partway | Press Try again. An unfinished install can't harm the board. |
| The screen stays black | Unplug the board and plug it back in. |

## Build it yourself

With [PlatformIO](https://platformio.org/install/cli) and the board plugged in:

```bash
pio run -t upload
```

| Folder | What's in it |
|---|---|
| `src/` | The firmware: motion sensor, buttons, screen, Wi-Fi and MIDI |
| `web/` | The phone page, with the whole synthesizer in it. Run `python3 tools/embed_page.py` after changing it |
| `installer/` | The installer page's source. `python3 installer/build.py --compile` rebuilds `docs/` |
| `docs/` | The finished page, served by GitHub Pages |

## License

The code is under the [MIT license](LICENSE). Other people's open-source work is listed in [THIRD-PARTY.md](THIRD-PARTY.md). This is a hobby project and isn't connected with WEMOS or LOLIN.
