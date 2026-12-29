# TinyPhone

TinyPhone is a custom system for a phone sold as a Nokia 105 (TA-1034). Inside, it is an MT6260 clone, and its original system calls itself "Nokia 3310".

**TinyPhone runs only from memory.** Nothing has been written to the phone's storage, and taking the battery out brings the original system back.

It has been tested on one phone. Phones sold under the same name can have different hardware, so use it at your own risk. This project is not connected to Nokia, HMD or MediaTek.

## Set up the PC (Linux)

You need clang, lld, llvm and Python 3.

```bash
git clone https://github.com/Taqi-Eldeen/TinyPhone.git
cd TinyPhone
git clone https://github.com/ilyakurdyukov/mediatek_flash.git
make -C mediatek_flash/payload all CC="clang --target=armv5te-none-eabi -fuse-ld=lld" OBJCOPY=llvm-objcopy
python3 -m venv firmware/venv
firmware/venv/bin/pip install pyusb libusb-package
sh firmware/build.sh
```

`mediatek_flash` provides the small USB helper (`payload/payload.bin`) that the loader sends first.

Your user also needs permission to use the phone over USB. On most systems this rule in `/etc/udev/rules.d/71-mtk-brom.rules` does it; replug the phone afterwards:

```
SUBSYSTEM=="usb", ATTR{idVendor}=="0e8d", ATTR{idProduct}=="0003", TAG+="uaccess"
```

**Back up your phone's storage first** with `mtk_dump` from `mediatek_flash`, and keep that file private: it probably holds the IMEI.

## Load it onto the phone

1. Start the loader on the PC:
   ```bash
   cd firmware && venv/bin/python run.py 1800
   ```
   It waits up to 1800 seconds for the phone.
2. Connect the phone:
   - **TinyPhone already running:** keep the cable in and press `*` on the home screen or in the menu.
   - **Otherwise:** unplug the cable, take the battery out for 10 seconds, put it back, leave the phone off, then plug the cable in without holding any keys.

The loader switches on the phone's 4 MB memory, tests it, checks the upload, sets the clock from the PC and starts TinyPhone.

If the phone freezes or gets stuck, use the battery steps above.

## Using it

| Key | What it does |
|---|---|
| Left menu, OK or arrows | Open the menu from the home screen |
| Right menu or End | Go back |
| Right menu, on the home screen | Torch, or the app you chose |
| `1` to `9`, in the menu | Open that app on the current page |
| `#`, in the menu | Next page |
| `*`, on the home screen or in the menu | Hand the phone to the PC to load a new version |
| `#`, on the home screen | Try the next screen type. Only for a broken picture |

**Apps**
- Page 1: Phone, Snake, Blocks, 2048, Bricks, Mines, Dice, Paint, Torch
- Page 2: Stopwatch, Timer, Alarm, Calculator, Convert, Calendar, Notes, Settings, About
- Page 3: To-do, World, Days until, SOS light, Bird, Pong, Noughts, Pairs, Reflex

**Settings**
- Theme: dark, light or automatic (light from 7:00 to 19:00)
- Text: three styles; pick the one that looks clearest on the screen
- Home screen: wallpaper, clock style, place and colour, date, 12 or 24 hours, battery, right key
- Fix colours: if colours look inverted or swapped, press left or right until the names match the bars
- Also brightness, accent colour, time, date, key test, PC link and restart

## Limits

- No calls or SMS. The Phone app restarts into the original system for those.
- No sound. The timer and alarm flash the lights.
- It does not charge the battery, even with the cable in. Charge in the original system.
- Notes, settings, scores and the time are lost when the battery comes out.
- The world clock ignores summer time.

## Change it

Run these in `firmware/`:

| Command | What it does | Needs |
|---|---|---|
| `sh build.sh` | Builds `tinyphone.bin` and `art.bin` | clang, lld, llvm |
| `python3 art.py` | Remakes fonts, icons and wallpapers (`art.h`); build again after it | Pillow, Cantarell, Adwaita Sans |
| `python3 emu.py [folder]` | Tests every screen in an emulator and saves pictures; takes about 40 seconds | Python package `unicorn`, llvm |
| `venv/bin/python check_backup.py` | Compares samples of the phone's storage with the backup; only reads | the phone, connected as above |

| File | Contents |
|---|---|
| `main.c`, `start.s` | Start-up, screen, keys, lights, battery |
| `ui.c` | Drawing, themes, first games and tools, settings |
| `apps.c` | The other apps, menu and home screen |
| `panels.h` | Start-up commands for 11 screen types, from the original system |
| `fw.ld` | Where everything goes in memory |
| `phone.py` | USB connection; refuses to touch the storage controller |

`check_backup.py` expects the backup at `backup/phone-backup-4MB.bin`. The `.gitignore` keeps that folder out of the repository.

## Permanent install: not done yet

The idea is to keep the original system for calls and add TinyPhone beside it, in the last 1 MB of storage, which is empty in the backup. Before anything is written:

1. Check that the phone's start-up code accepts a change.
2. Prove on an empty spot that writing and restoring work. Restoring the backup has never been tested.

## Credits

- [mediatek_flash](https://github.com/ilyakurdyukov/mediatek_flash) for the USB helper and backup tool
- [fernly](https://github.com/xobs/fernly), [ALTROM](https://github.com/linux-dev-arch/ALTROM) and [re-mt6261](https://github.com/BlueTheBoss/re-mt6261) for hardware notes
- Fonts: Cantarell and Adwaita Sans (SIL Open Font License), drawn into `art.h`
- `panels.h`, the key map and some start-up values were read from the phone's original system so that the hardware works

TinyPhone's own code is under the MIT License.
