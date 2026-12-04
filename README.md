# uniLoader

**uniLoader** is a minimalistic loader, capable of booting Linux kernels.
It can be used as an intermediate bootloader, providing a clean booting
environment in case of a forced and buggy bootloader.

---

## Supported Architectures
- ARMv7
- ARMv8

---

## Make Syntax
```bash
make ARCH=$(arch) CROSS_COMPILE=$(toolchain)
```
---

## Building Example
```bash
sudo apt install aarch64-linux-gnu
git clone https://github.com/ivoszbg/uniLoader
cd uniLoader
cp /home/user/linux/arch/arm64/boot/Image blob/Image
cp /home/user/linux/arch/arm64/boot/dts/exynos/exynos8895-dreamlte.dtb blob/dtb
cp /home/user/ramdisk.gz blob/ramdisk
make ARCH=aarch64 CROSS_COMPILE=aarch64-linux-gnu- dreamlte_defconfig
make ARCH=aarch64 CROSS_COMPILE=aarch64-linux-gnu-
```

### Build with Clang and LLVM toolchain
```bash
make ARCH=aarch64 LLVM=1 dreamlte_defconfig
make ARCH=aarch64 LLVM=1
```

```bash
make ARCH=aarch64 CROSS_COMPILE=aarch64-linux-gnu- LLVM=/bin dreamlte_defconfig
make ARCH=aarch64 CROSS_COMPILE=aarch64-linux-gnu- LLVM=/bin
```

## Samsung Wave GT-S8500 FOTA handoff diagnostic

`s8500_handoff_test_defconfig` builds a raw ARM loader image with no embedded
kernel, DeviceTree, or ramdisk. It expects FOTA to have initialized DRAM and
the FIMD display. The first instructions paint a green strip into the first
enabled FIMD window before C startup. The C diagnostic paints the checkerboard
before running uniLoader's console, board, and driver initialization hooks.
Since XNU embedding is disabled, XNU-specific fixed
framebuffer probes are not built; uniLoader reads an enabled FIMD window's
framebuffer base, resolution, and line stride, detects its 16- or 24-bit pixel
format and the corresponding 16- or 32-bit storage width, paints a full-screen
checkerboard, and halts.
This tests the FOTA-to-uniLoader handoff only; it does not boot XNU or validate
the display timing or pixel format.

Build the uncompressed `uniLoader` output:

```sh
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- s8500_handoff_test_defconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi-
```

The resulting `uniLoader` is the raw image expected at `/g/uniloader` by the
S8500 FOTA loader. This diagnostic has not been validated on hardware.


## License
This project is licensed under GPLv2.
