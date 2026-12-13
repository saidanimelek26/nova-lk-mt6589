# NOVA LK for MT6589

Standalone Little Kernel build for the MediaTek MT6589 platform, used as the
bootloader of the Supra M845G tablet.  It provides the NOVA boot menu with
key and touch input, and hands control back to the MediaTek loader for the
normal, recovery and fastboot paths.

## Requirements

- arm-linux-androideabi-gcc 4.9 (or a compatible EABI toolchain)
- GNU make, python3

## Build

```sh
TOOLCHAIN_BIN=$HOME/toolchains/arm-linux-androideabi-4.9/bin ./build.sh
```

The script accepts `clean` and `-jN`.  Output is written to
`build/build-asus/`:

```text
lk               ELF image
lk.bin           bootloader image (512-byte MTK header + payload)
logo.bin         boot logo
```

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
