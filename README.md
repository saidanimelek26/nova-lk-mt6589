# NOVA LK for MT6589

Standalone Little Kernel build for the MediaTek MT6589 platform, used as the
bootloader of the Supra M845G tablet.  It provides the NOVA boot menu, with key
input and an experimental Goodix GT911 touch driver, and hands control back to
the MediaTek loader for the normal, recovery and fastboot paths.

## Requirements

- arm-linux-androideabi-gcc 4.9 (or a compatible EABI toolchain)
- GNU make, python3

## Build

```sh
TOOLCHAIN_BIN=$HOME/toolchains/arm-linux-androideabi-4.9/bin ./build.sh
```

The script accepts `clean` and `-jN`.  Output is written to `build/build-asus/`:

```text
lk                ELF image
lk.bin            bootloader image (512-byte MTK header + payload)
lk-no-mtk-header.bin
logo.bin          boot logo
```

`lk.bin` is the image written to the UBOOT partition.

## Configuration

`local.mk` enables the boot menu:

```make
MTK_NOVA_BOOT_MENU := yes
```

The GT911 driver is experimental.  It is compiled out by default; set
`NOVA_TOUCH_ENABLE` to 1 in `app/mt_boot/nova_menu.c` to include it.  The menu
is drawn before touch initialisation, so a touch failure cannot hide it.

After the menu, LK leaves the hardware watchdog disabled for the kernel
handoff.  LK arms it with a 10 s timeout, which is shorter than the kernel boot
time and caused resets before the kernel watchdog driver was probed.

## Layout

```text
app/mt_boot/     bootloader core, NOVA menu and GT911 touch
custom/asus/     board customisation (LCD, keys, logo, battery)
platform/mediatek/mt6589/  platform drivers
boot/            boot image parsers
dev/             video, keys and other devices
```

## Touch

The Goodix GT911 is connected to I2C0 at address 0x5D, with reset on GPIO140
and interrupt on GPIO124.  The driver powers VGP5 and VGP6, performs the
address-select reset sequence and reads the point data through separate I2C
write and read transfers, because the MT6589 controller does not handle a
repeated start reliably.

## Flashing

`lk.bin` is written to the UBOOT partition with the MT6589 download tool, or
with the scatter file used for the device.  Flashing the wrong image to the
preloader partition will brick the device; verify the target before writing.
