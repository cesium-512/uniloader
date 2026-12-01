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

## Galaxy S GT-I9000 (galaxysmtd) XNU bring-up

The `galaxysmtd_defconfig` is an experimental ARMv7/XNU loader configuration
for the S5PC110-based Galaxy S. It reuses the XNU boot-argument and entry
handoff path, uses the verified UART2 address, and disables framebuffer marker
writes and generic DRAM probing. It assumes the preceding bootloader has
already initialized DRAM and UART.

The configuration intentionally exposes only the first verified contiguous
80 MiB RAM bank to XNU. It is for early bring-up and is not sufficient evidence
that iOS will boot or run; the other Galaxy S DRAM banks are discontiguous and
must not be treated as one continuous range without XNU memory-map support.
The framebuffer is disabled because no Galaxy S framebuffer handoff has been
verified. There is no Galaxy S XNU driver support in this configuration.

With the iPhone3,1 iOS 6.1.3 kernel and the experimental Apple-format tree
generated in the sibling `i9000_xnu` workspace, the local build inputs can be
prepared as follows:

```sh
cp ../i9000_xnu/build/firmware/kernelcache.n90.macho blob/Image
cp ../i9000_xnu/build/firmware/DeviceTree.galaxys.bin blob/dtb
: > blob/ramdisk
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- galaxysmtd_defconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi-
```

These firmware-derived files are local build inputs and must not be committed.
The resulting `uniLoader` is only a loader image; this does not package it for
the Galaxy S boot chain, establish a safe flashing procedure, or constitute a
successful XNU/iOS boot. Do not flash it based on this configuration alone.

---

## License
This project is licensed under GPLv2.
