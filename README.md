# Munbyn Linux driver

[![CI](https://github.com/trapp01/munbyn-linux-driver/actions/workflows/ci.yml/badge.svg)](https://github.com/trapp01/munbyn-linux-driver/actions/workflows/ci.yml)
[![Licence: MPL 2.0](https://img.shields.io/badge/licence-MPL%202.0-7b3fb5.svg)](LICENSE)

A free, open-source Linux (CUPS) driver for Munbyn ITPP941 thermal label printers.

Munbyn's [driver page](https://support.munbyn.com/hc/en-us/articles/6092502480787-Printer-Drivers-SDK-Download)
lists no Linux driver for the ITPP941 family. This one sends the printer the same
commands as Munbyn's macOS driver.

- **One small filter.** About 200 lines of C that turn each page into a TSPL bitmap.
- **The same settings as the official driver.** Label size, gap or black-mark
  media, darkness, speed, offsets and rotation.
- **Any printer name.** It never checks what the USB device calls itself, so there
  is no "No Available Printer." error.
- **Packages for Intel/AMD and ARM.** A `.deb` for Ubuntu, Debian, Mint and
  Raspberry Pi OS, and a Makefile for everything else.

## Status

This is an early release.

| Check | Result |
|---|---|
| Output compared with Munbyn's macOS driver, 203 dpi | Byte-identical for the same page, across all four rotations, gap, black-mark and continuous media, and darkness, speed and offset changes |
| Installed and printed through CUPS on Ubuntu 24.04, amd64 and arm64 | Passes on every commit ([test/smoke.sh](test/smoke.sh)) |
| Printed on a real printer from Linux | ITPP941B on Linux Mint 22.3 (amd64), 4 x 6 in labels, from `lp` and from Firefox |
| 300 dpi model | Untested. The size maths was read from Munbyn's 300 dpi driver; its output has not been compared |

If you print with it, please [open an issue](https://github.com/trapp01/munbyn-linux-driver/issues/new/choose)
saying which model and distro, whether it worked or not.

## Printers

| Printer | Settings file |
|---|---|
| ITPP941, ITPP941B, ITPP941BP (203 dpi) | `munbyn-itpp941.ppd` |
| ITPP941 (300DPI) | `munbyn-itpp941-300dpi.ppd` |

Munbyn's macOS driver sends the same commands to the ITPP942, ITPP130, ITPP249,
RW411, RW411B, RW301 and RW301B, so the 203 dpi settings file may work for those
too. None of them has been tried.

## Install

On Ubuntu, Debian, Mint or Raspberry Pi OS, download the package for your CPU
(`amd64` for Intel/AMD, `arm64` for a 64-bit Raspberry Pi) and install it:

```sh
wget https://github.com/trapp01/munbyn-linux-driver/releases/latest/download/munbyn-itpp941_amd64.deb
sudo apt install ./munbyn-itpp941_amd64.deb
```

apt may end with a line starting `N: Download is performed unsandboxed as root`. That is a
notice about where the file was read from, and the install has still completed.

On any other distro, build it. You need a C compiler, `make` and the CUPS
development files (`cups-devel` on Fedora, `libcups` on Arch):

```sh
git clone https://github.com/trapp01/munbyn-linux-driver.git && cd munbyn-linux-driver
make
sudo make install
```

## Add the printer

Plug the printer in, switch it on, and find its address:

```sh
sudo lpinfo -v | grep -i usb
```

That prints a line such as `direct usb://Munbyn/ITPP941?serial=941B0000000000`. Add the printer
with your own `usb://` address in place of the one below:

```sh
sudo lpadmin -p Munbyn -E -v "usb://Munbyn/ITPP941?serial=941B0000000000" -P /usr/share/cups/model/munbyn-itpp941.ppd
```

`lpadmin` warns that printer drivers are deprecated; the printer is still added.

Print the test label from this repo, a black block with a few bars:

```sh
wget https://raw.githubusercontent.com/trapp01/munbyn-linux-driver/main/test/label.pdf
lp -d Munbyn label.pdf
```

Your desktop's printer settings work as well: add the printer there and pick
"Munbyn ITPP941 Label Printer" as the driver.

## Settings

The default is a 4 x 6 in label with gaps, darkness 8 and speed 4. Change a
default with `lpadmin`, or one job with `lp -o`:

```sh
sudo lpadmin -p Munbyn -o PageSize=w283h283 -o Darkness=10
lp -d Munbyn -o Rotate=1 label.pdf
```

| Setting | Values |
|---|---|
| `PageSize` | a label size from the list, or `Custom.WIDTHxHEIGHTmm` |
| `MediaTracking` | `Gap`, `Continuous`, `BLine` (black mark) |
| `GapHeight`, `GapOffset` | 0 to 10 (mm) |
| `Darkness` | `Default` (the printer's own setting) or 0 to 15 |
| `PrintSpeed` | `Default` or 2 to 8 (inches per second) |
| `HorizontalOffset`, `VerticalOffset` | -20 to 20 (mm) |
| `Rotate` | `0` none, `1` 180 degrees, `2` 90 degrees, `3` 270 degrees |

`lpoptions -p Munbyn -l` lists every setting, every label size and the current values.

## If it does not print right

- **Labels skip or stop part way.** Set `PageSize` to the label you loaded and
  `MediaTracking` to its kind, then let the printer measure the label (on most
  models, hold the feed button until it beeps).
- **Too faint or too dark.** Raise or lower `Darkness`.
- **Shifted print.** Use `HorizontalOffset` and `VerticalOffset`.
- **Nothing comes out.** `lpstat -p Munbyn` shows the queue's state, and
  `/var/log/cups/error_log` has the reason.

## How it works

CUPS renders the job to a grey bitmap at the printer's resolution and hands it to
`rastertomunbyn`. For each page the filter writes TSPL: `SIZE`, `REFERENCE`,
`GAP` or `BLINE`, `DENSITY`, `SPEED`, `CLS`, one `BITMAP` holding the whole
label, and `PRINT`. Grey below 201 of 255 prints black. The sequence and the
threshold were read from Munbyn's macOS driver, and the output was compared with
it byte for byte.

## Build and test

```sh
./build-deb.sh amd64    # or arm64; writes dist/munbyn-itpp941_<arch>.deb
./test/smoke.sh amd64   # installs it in a clean Ubuntu container and prints through CUPS
```

Both need Docker. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Uninstall

```sh
sudo lpadmin -x Munbyn
sudo apt remove munbyn-itpp941    # or: sudo make uninstall
```

## Licence

[MPL 2.0](LICENSE). This project is not affiliated with or endorsed by Munbyn.
