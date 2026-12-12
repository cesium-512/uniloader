// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2022, Ivaylo Ivanov <ivo.ivanov.ivanov1@gmail.com>
 */

#include <board.h>
#include <drivers/framework.h>
#include <lib/console.h>
#include <main/boot.h>
#include <main/main.h>
#include <lib/debug.h>

extern struct board_data board_ops;

#ifdef CONFIG_GALAXYSMTD_RECOVERY_DIAGNOSTIC
extern void galaxysmtd_show_recovery_diagnostic(void);

void main(void *dt, void *kernel, void *ramdisk)
{
	(void)dt;
	(void)kernel;
	(void)ramdisk;

	galaxysmtd_show_recovery_diagnostic();
	for (;;)
		__asm__ volatile ("wfi");
}
#elif defined(CONFIG_SAMSUNG_WAVE_HANDOFF_TEST)
#define FIMD_BASE		0xF8000000
#define FIMD_VIDTCON2		(FIMD_BASE + 0x0018)
#define FIMD_WINCON0		(FIMD_BASE + 0x0020)
#define FIMD_VIDW00ADD2		(FIMD_BASE + 0x0100)

static void wave_show_handoff_marker(void)
{
	static const unsigned int framebuffer_offsets[] = {
		0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0
	};
	volatile unsigned int *vidtcon2 =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	volatile unsigned char *framebuffer;
	unsigned int width, height, stride, fb_base, bytes_per_pixel;
	unsigned int tile_width, tile_height;
	unsigned int window, wincon, y;

	width = (*vidtcon2 & 0x7FF) + 1;
	height = ((*vidtcon2 >> 11) & 0x7FF) + 1;
	for (window = 0; window < 5; window++) {
		volatile unsigned int *wincon_reg =
			(volatile unsigned int *)(unsigned long)
			(FIMD_WINCON0 + window * 4);

		wincon = *wincon_reg;
		if (wincon & 1)
			break;
	}
	if (window == 5)
		for (;;)
			__asm__ volatile ("wfi");

	{
		volatile unsigned int *vidw_add0 =
			(volatile unsigned int *)(unsigned long)
			(FIMD_BASE + framebuffer_offsets[window]);
		volatile unsigned int *vidw_add2 =
			(volatile unsigned int *)(unsigned long)
			(FIMD_VIDW00ADD2 + window * 4);

		fb_base = *vidw_add0;
		stride = (*vidw_add2 & 0x1FFF) +
			 ((*vidw_add2 >> 13) & 0x1FFF);
	}

	switch ((wincon >> 2) & 0xF) {
	case 0x5:
	case 0x7:
		bytes_per_pixel = 2;
		break;
	case 0x8:
	case 0xB:
		bytes_per_pixel = 4;
		break;
	default:
		for (;;)
			__asm__ volatile ("wfi");
	}

	if (fb_base == 0 || width > 1024 || height > 2048 ||
	    stride < width * bytes_per_pixel || stride > 8192)
		for (;;)
			__asm__ volatile ("wfi");

	framebuffer = (volatile unsigned char *)(unsigned long)fb_base;
	tile_width = width / 4;
	tile_height = height / 4;
	if (tile_width == 0)
		tile_width = 1;
	if (tile_height == 0)
		tile_height = 1;

	for (y = 0; y < height; y++) {
		unsigned int x;
		volatile unsigned char *row = framebuffer + y * stride;

		for (x = 0; x < width; x++) {
			unsigned int byte;
			unsigned char value =
				((x / tile_width + y / tile_height) & 1) ?
				0x00 : 0xFF;

			for (byte = 0; byte < bytes_per_pixel; byte++)
				row[x * bytes_per_pixel + byte] = value;
		}
	}
}

void main(void *dt, void *kernel, void *ramdisk)
{
	(void)dt;
	(void)kernel;
	(void)ramdisk;

	wave_show_handoff_marker();
	early_console_init();
	INITCALL(board_ops.ops.early_init);
	driver_probe_all(board_ops.devices, board_ops.num_devices);
	printk(KERN_INFO, "uniLoader initialized on %s\n", board_ops.name);
	INITCALL(board_ops.ops.late_init);

	for (;;)
		__asm__ volatile ("wfi");
}
#else
static void print_splash(void)
{
	printk(KERN_INFO, "             .__.____                     .___\n");
	printk(KERN_INFO, " __ __  ____ |__|    |    _________     __| _/___________\n");
	printk(KERN_INFO, "|  |  \\/    \\|  |    |   /  _ \\__  \\   / __ |/ __ \\_  __\\\n");
	printk(KERN_INFO, "|  |  /   |  \\  |    |__(  <_> ) __ \\_/ /_/ \\  ___/|  |\\/\n");
	printk(KERN_INFO, "|____/|___|  /__|_______ \\____(____  /\\____ |\\___  >__|\n");
	printk(KERN_INFO, "           \\/           \\/         \\/      \\/    \\/\n");

	printk(KERN_INFO, "passed board initialization\n");
	printk(KERN_INFO, "welcome to uniLoader %s on %s\n", VER_TAG, board_ops.name);
}

extern void fb_mark_asm(unsigned int byte_off, unsigned int color);
extern void wave_init_bar(unsigned int step);

void main(void* dt, void* kernel, void* ramdisk)
{
#if defined(CONFIG_SAMSUNG_WAVE) && defined(CONFIG_EMBED_XNU)
	wave_boot_marker(1);
#endif
	wave_init_bar(0);
	early_console_init();
	wave_init_bar(1);

	INITCALL(board_ops.ops.early_init);
	wave_init_bar(2);

	driver_probe_all(board_ops.devices, board_ops.num_devices);
	wave_init_bar(3);

	print_splash();
	wave_init_bar(4);

	INITCALL(board_ops.ops.late_init);
	wave_init_bar(5);

	/* Framebuffer console is live now - dump handover environment. */
	{
		extern unsigned int entered_hyp;
		unsigned int sctlr, cpacr, cpsr_v;

		__asm__ __volatile__("mrc p15, 0, %0, c1, c0, 0"
				     : "=r"(sctlr));
		__asm__ __volatile__("mrc p15, 0, %0, c1, c0, 2"
				     : "=r"(cpacr));
		__asm__ __volatile__("mrs %0, cpsr" : "=r"(cpsr_v));
		printk(KERN_INFO, "cpu: CPSR=%08x SCTLR=%08x CPACR=%08x\n",
		       cpsr_v, sctlr, cpacr);
		printk(KERN_INFO, "entered_hyp=%u\n", entered_hyp);
		wave_init_bar(6);

#if defined(CONFIG_SAMSUNG_J1XLTE)
		/* BRING-UP (J1): probe physical DRAM windows left free by
		 * S-Boot.  Not valid on QEMU virt - those addresses are
		 * outside the 0x40000000 RAM and would abort. */
		{
			static const unsigned int probes[] = {
				0x20630000, 0x20800000, 0x21000000, 0x22001000,
				0x24000000, 0x28000000, 0x30000000, 0x38000000,
				0x40000000, 0x48000000, 0x50000000, 0x55000000
			};
			unsigned int i;

			for (i = 0; i < sizeof(probes) / sizeof(probes[0]); i++) {
				volatile unsigned int *p =
					(volatile unsigned int *)probes[i];
				unsigned int v;

				p[0] = 0xA5A55A5A;
				p[1] = probes[i];
				v = p[0];
				printk(KERN_INFO, "memtest %08x: %s\n", probes[i],
				       (v == 0xA5A55A5A && p[1] == probes[i]) ?
						"OK" : "FAIL");
			}
		}
#endif
	}

	wave_init_bar(7);
	boot_kernel(dt, kernel, ramdisk);
	wave_init_bar(8);

	// todo: reset the board?
	printk(KERN_EMERG, "Something wrong happened, we shouldn't be here. Hanging....\n");
	HANG();
}
#endif
