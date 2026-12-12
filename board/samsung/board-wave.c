// SPDX-License-Identifier: GPL-2.0-only

#include <board.h>
#include <lib/console.h>
#include <lib/debug.h>
#include <lib/simplefb.h>
#include <stdint.h>
#include <string.h>

#if defined(CONFIG_EMBED_XNU)
#define FIMD_BASE		0xF8000000
#define FIMD_VIDTCON2		(FIMD_BASE + 0x0018)
#define FIMD_WINCON0		(FIMD_BASE + 0x0020)
#define FIMD_VIDW00ADD2		(FIMD_BASE + 0x0100)
#define MAX_FB_WIDTH		1024
#define MAX_FB_HEIGHT		2048
#define MAX_FB_LINE_LENGTH	8192

extern struct video_info *fb_info;

uint32_t wave_xnu_diag_stack[1024] __attribute__((aligned(8)));

static struct video_info wave_fb;

static void wave_print_translation(unsigned int va, unsigned int ttbr,
				   unsigned int n, int ttbr1)
{
	unsigned int base, index, desc, table_size;
	uint64_t end, memory_end;
	volatile unsigned int *l1;

	if (n > 7)
		return;
	base = ttbr1 ? ttbr & 0xFFFFC000U :
		ttbr & ~((1U << (14 - n)) - 1);
	table_size = ttbr1 ? 0x4000U : 1U << (14 - n);
	end = (uint64_t)base + table_size;
	memory_end = (uint64_t)CONFIG_XNU_PHYS_BASE + CONFIG_XNU_MEMSIZE;
	if (base < CONFIG_XNU_PHYS_BASE || end > memory_end) {
		printk(KERN_WARNING, "XNU map: table %08x size %x out of RAM",
		       base, table_size);
		return;
	}

	index = ttbr1 ? (va >> 20) & 0xFFFU :
		(va >> 20) & ((1U << (12 - n)) - 1);
	l1 = (volatile unsigned int *)(unsigned long)(base + index * 4);
	desc = *l1;
	printk(KERN_NOTICE, "XNU map: VA=%08x L1[%03x]=%08x",
	       va, index, desc);

	if ((desc & 3) == 1) {
		unsigned int l2_base = desc & 0xFFFFFC00U;
		unsigned int l2_index = (va >> 12) & 0xFFU;
		unsigned int l2_desc;

		if ((uint64_t)l2_base + 0x400U > memory_end) {
			printk(KERN_WARNING, "XNU map: L2 table %08x out of RAM",
			       l2_base);
			return;
		}
		l2_desc = *(volatile unsigned int *)(unsigned long)
			  (l2_base + l2_index * 4);

		printk(KERN_NOTICE, "XNU map: L2[%02x]=%08x",
		       l2_index, l2_desc);
	}
}

const struct video_info *wave_get_video_info(void)
{
	return wave_fb.address ? &wave_fb : NULL;
}

static unsigned int wave_fb_reg(unsigned int address)
{
	return *(volatile unsigned int *)(unsigned long)address;
}

static void wave_lcd_console_write(int level, const char *prefix,
				  const char *msg)
{
	static const color level_colors[] = {
		[KERN_EMERG] = {255, 0, 0, 255},
		[KERN_ALERT] = {255, 165, 0, 255},
		[KERN_CRIT] = {255, 255, 0, 255},
		[KERN_ERR] = {255, 0, 0, 255},
		[KERN_WARNING] = {255, 255, 0, 255},
		[KERN_NOTICE] = {0, 255, 0, 255},
		[KERN_INFO] = {255, 192, 0, 255},
		[KERN_DEBUG] = {192, 192, 192, 255},
	};
	const color body_color = {255, 255, 255, 255};
	color prefix_color = {255, 255, 255, 255};
	int prefix_width;

	if (level >= 0 &&
	    level < (int)(sizeof(level_colors) / sizeof(level_colors[0])))
		prefix_color = level_colors[level];

	prefix_width = (int)strlen(prefix) * 8 * wave_fb.scale_f;
	__simplefb_raw_print(prefix, 0, FB_TEXT_TOP_PADDING, prefix_color);
	__simplefb_raw_print(msg, prefix_width, FB_TEXT_TOP_PADDING, body_color);
	__simplefb_raw_print("\n", 0, FB_TEXT_TOP_PADDING, body_color);
}

static const struct console wave_lcd_console = {
	.write = wave_lcd_console_write,
};

static void wave_print_mmu_state(void)
{
	unsigned int sctlr, ttbcr, ttbr0, ttbr1, dacr;
	unsigned int n, fb_pa, fb_va;
	unsigned int diag_pa, diag_va;

	__asm__ volatile ("mrc p15, 0, %0, c1, c0, 0" : "=r"(sctlr));
	__asm__ volatile ("mrc p15, 0, %0, c2, c0, 2" : "=r"(ttbcr));
	__asm__ volatile ("mrc p15, 0, %0, c2, c0, 0" : "=r"(ttbr0));
	__asm__ volatile ("mrc p15, 0, %0, c2, c0, 1" : "=r"(ttbr1));
	__asm__ volatile ("mrc p15, 0, %0, c3, c0, 0" : "=r"(dacr));

	printk(KERN_NOTICE, "XNU pre-MMU: SCTLR=%08x TTBCR=%08x",
	       sctlr, ttbcr);
	printk(KERN_NOTICE, "XNU pre-MMU: TTBR0=%08x TTBR1=%08x",
	       ttbr0, ttbr1);
	printk(KERN_NOTICE, "XNU pre-MMU: DACR=%08x", dacr);

	n = ttbcr & 7;
	wave_print_translation(0x20086000, ttbr0, n, 0);
	wave_print_translation(0x80086000, ttbr1, n, 1);
	wave_print_translation(0x202d9000, ttbr0, n, 0);
	wave_print_translation(0x802d9000, ttbr1, n, 1);
	diag_pa = (unsigned int)(uintptr_t)wave_xnu_diag_stack;
	if (diag_pa >= CONFIG_XNU_PHYS_BASE) {
		diag_va = CONFIG_XNU_VIRT_BASE +
			  (diag_pa - CONFIG_XNU_PHYS_BASE);
		wave_print_translation(diag_pa, ttbr0, n, 0);
		wave_print_translation(diag_va, ttbr1, n, 1);
	}
	fb_pa = (unsigned int)(uintptr_t)wave_fb.address;
	if (fb_pa >= CONFIG_XNU_PHYS_BASE) {
		fb_va = CONFIG_XNU_VIRT_BASE +
			(fb_pa - CONFIG_XNU_PHYS_BASE);
		wave_print_translation(fb_pa, ttbr0, n, 0);
		wave_print_translation(fb_va, ttbr1, n, 1);
	}
	wave_print_translation(0x22000000, ttbr0, n, 0);
	wave_print_translation(0x82000000, ttbr1, n, 1);
}

void wave_boot_marker(unsigned int stage)
{
	/* Boot-stage markers disabled: the interposed stubs in start.S still
	 * run (harmless), but no progress bars / "XNU early" text are drawn. */
	if (1)
		return;
	static unsigned int xnu_stage_reported;
	static const char *const xnu_stage_messages[] = {
		"entry reached",
		"boot arguments read",
		"page-table setup started",
		"clearing page tables",
		"installing page mappings",
		0,
		"second cache maintenance pass",
		"cache maintenance complete",
		"setting up XNU stack",
		"XNU stack loaded",
		"L2 cache configuration applied",
		"domain access control programmed",
		"MMU enable is next",
	};
	static const unsigned int framebuffer_offsets[] = {
		0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0
	};
	const unsigned int color_32 = 0xFF00FF00;
	const unsigned short color_16 = 0x07E0;
	volatile unsigned int *vidtcon2 =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	volatile unsigned char *framebuffer;
	unsigned int width, height, stride, fb_base, bytes_per_pixel;
	unsigned int window, wincon, x, y;

	if (stage < 1 || stage > 20)
		return;

	if (stage >= 8 && stage <= 20 &&
	    xnu_stage_messages[stage - 8] &&
	    !(xnu_stage_reported & (1U << stage))) {
		xnu_stage_reported |= 1U << stage;
		printk(KERN_NOTICE, "XNU early: %s",
		       xnu_stage_messages[stage - 8]);
		if (stage == 20)
			wave_print_mmu_state();
	}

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
		return;

	fb_base = *(volatile unsigned int *)(unsigned long)
		(FIMD_BASE + framebuffer_offsets[window]);
	stride = (*(volatile unsigned int *)(unsigned long)
		  (FIMD_VIDW00ADD2 + window * 4) & 0x1FFF) +
		 ((*(volatile unsigned int *)(unsigned long)
		   (FIMD_VIDW00ADD2 + window * 4) >> 13) & 0x1FFF);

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
		return;
	}
	if (!fb_base || width < 140 ||
	    height < 204 + (stage - 1) * 32 ||
	    stride < width * bytes_per_pixel || stride > 8192)
		return;

	framebuffer = (volatile unsigned char *)(unsigned long)fb_base;
	for (y = 192 + (stage - 1) * 32;
	     y < 204 + (stage - 1) * 32; y++) {
		for (x = 8; x < 136; x++) {
			volatile unsigned char *pixel =
				framebuffer + y * stride + x * bytes_per_pixel;

			if (bytes_per_pixel == 2)
				*(volatile unsigned short *)pixel = color_16;
			else
				*(volatile unsigned int *)pixel = color_32;
		}
	}

}
#endif

static int wave_init(void)
{
#if defined(CONFIG_EMBED_XNU)
	/* LCD console on the REAL S-Boot scanout buffer - no FIMD repoint.
	 * All kernel debug goes to a DRAM log instead of the screen. */
	static const unsigned int framebuffer_offsets[] = {
		0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0
	};
	volatile unsigned int *vidtcon2 =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	unsigned int width, height, wincon = 0, window, fb_base;
	unsigned int line_length, bytes_per_pixel;
	uint64_t framebuffer_end;

	width = (*vidtcon2 & 0x7FF) + 1;
	height = ((*vidtcon2 >> 11) & 0x7FF) + 1;
	for (window = 0; window < 5; window++) {
		wincon = wave_fb_reg(FIMD_WINCON0 + window * 4);
		if (wincon & 1)
			break;
	}
	if (window == 5 || width < 140 || width > MAX_FB_WIDTH ||
	    height < 400 || height > MAX_FB_HEIGHT)
		return 0;

	fb_base = wave_fb_reg(FIMD_BASE + framebuffer_offsets[window]);
	line_length = wave_fb_reg(FIMD_VIDW00ADD2 + window * 4);
	line_length = (line_length & 0x1FFF) +
		      ((line_length >> 13) & 0x1FFF);

	switch ((wincon >> 2) & 0xF) {
	case 0x5:
		bytes_per_pixel = 2;
		wave_fb.format = FB_FORMAT_RGB565;
		break;
	case 0x7:
		bytes_per_pixel = 2;
		wave_fb.format = FB_FORMAT_ARGB1555;
		break;
	case 0x8:
	case 0xB:
		bytes_per_pixel = 4;
		wave_fb.format = FB_FORMAT_ARGB8888;
		break;
	default:
		return 0;
	}

	if (!fb_base || line_length < width * bytes_per_pixel ||
	    line_length > MAX_FB_LINE_LENGTH ||
	    line_length > 0xFFFFFFFFU / height)
		return 0;

	framebuffer_end = (uint64_t)fb_base +
			  (uint64_t)line_length * height;
	if (framebuffer_end > 0x80000000ULL || framebuffer_end < fb_base) {
		printk(KERN_WARNING,
		       "wave: framebuffer %08x-%08x outside usable range\n",
		       fb_base, (unsigned int)framebuffer_end);
		return 0;
	}

	wave_fb.width = width;
	wave_fb.height = height;
	wave_fb.stride = bytes_per_pixel;
	wave_fb.line_length = line_length;
	wave_fb.scale = 0;
	wave_fb.address = (void *)(unsigned long)fb_base;
	wave_fb.bg_enable = 1;
	wave_fb.bg.r = 0; wave_fb.bg.g = 0; wave_fb.bg.b = 0; wave_fb.bg.a = 255;
	fb_info = &wave_fb;
	wave_fb.scale_f = get_font_scale_factor();
	console_register(&wave_lcd_console);
	printk(KERN_INFO, "wave: LCD console ready (%ux%u, %u bpp)\n",
	       width, height, bytes_per_pixel * 8);

	/* Loader diagnostic stash at 0x47F007C0 (written when a kernel
	 * marker fails to arm).  Read BEFORE the dump below clears the
	 * page.  Compact: 12 words, two lines. */
	{
		volatile uint32_t *dg = (volatile uint32_t *)0x47F007C0u;
		if (dg[0] == 0x584E5544u) {
			unsigned int i;
			printk(KERN_NOTICE, "XNU-DIAG ep=%08x insn=%08x d=%08x\n",
			       dg[1], dg[2], dg[3]);
			for (i = 0; i < 8; i += 4)
				printk(KERN_NOTICE, "XNU-CTX %08x %08x %08x %08x\n",
			       dg[4 + i], dg[5 + i], dg[6 + i], dg[7 + i]);
		}
	}

	/* XNU shim debug lives at PA 0x47F00000.  Probe it FIRST: upper
	 * bank0 addresses (0x27400000, 0x27F80000) hang this bus on read,
	 * so only bank1 is safe to touch here. */
	{
		volatile uint32_t *p = (volatile uint32_t *)0x47F00000u;
		uint32_t old = p[0], back;
		p[0] = 0xA5A5A5A5u;
		__asm__ __volatile__("dsb sy" ::: "memory");
		back = p[0];
		p[0] = old;
		__asm__ __volatile__("dsb sy" ::: "memory");
		printk(KERN_NOTICE, "XNU-B1 47F00000 rd=%08x %s\n",
		       back, back == 0xA5A5A5A5u ? "OK" : "BAD");
	}
	{
		static const uint32_t dbg_addrs[] = { 0x47F00000u };
		unsigned int di;
		for (di = 0; di < 1; di++) {
			volatile uint32_t *mb =
				(volatile uint32_t *)dbg_addrs[di];
			uint32_t n, li, ca, tpos, w0, w1, w6, w7;
			w0 = mb[0]; w1 = mb[1]; w6 = mb[6]; w7 = mb[7];
			printk(KERN_NOTICE, "XNU-REG %08x mg=%08x ty=%u idx=%u tp=%u\n",
			       dbg_addrs[di], w0, w1, w6, w7);
			n = w6;
			if (n > 512)
				continue;	/* garbage region: summary only */
			if (w0 == 0x4B524E4Cu)
				printk(KERN_EMERG,
				       "XNU-DBG type=%u LR=%08x SPSR=%08x DFAR=%08x IFAR=%08x\n",
				       w1, mb[2], mb[3], mb[4], mb[5]);
			if (n) {
				printk(KERN_NOTICE, "XNU-LOG %08x n=%u:",
				       dbg_addrs[di], n);
				for (li = 0; li < n && li < 96; li++)
					printk(KERN_NOTICE, " %u",
					       mb[16 + li]);
				if (n > 96)
					printk(KERN_NOTICE, " ...");
				printk(KERN_NOTICE, "\n");
			}
			/* kernel console text ring at +0x1000, pos at +0x1C.
			 * Print the tail (most recent = where it hung). */
			tpos = w7;
			if (tpos > 0x70000)
				tpos = 0;
			if (tpos) {
				uint32_t tstart, tl;
				static char tbuf[4097];
				volatile char *tbase =
					(volatile char *)dbg_addrs[di] + 0x1000;
				tstart = tpos > 4096 ? tpos - 4096 : 0;
				for (tl = tstart; tl < tpos; tl++) {
					char ch = tbase[tl];
					tbuf[tl - tstart] =
						(ch >= 32 && ch < 127) ? ch : '.';
				}
				tbuf[tpos - tstart] = 0;
				printk(KERN_NOTICE, "XNU-TXT %08x pos=%u tail:\n%s\n",
				       dbg_addrs[di], tpos, tbuf);
			}
			memset((void *)dbg_addrs[di], 0, 0x800);
			for (ca = dbg_addrs[di];
			     ca < dbg_addrs[di] + 0x800; ca += 32)
				__asm__ __volatile__(
					"mcr p15, 0, %0, c7, c10, 1"
					:: "r"(ca) : "memory");
			__asm__ __volatile__("dsb sy" ::: "memory");
		}
		printk(KERN_NOTICE, "XNU-END\n");
	}

	/* uniLoader printk ring at 0x47F00800 ('ULOG'): pos at +4, data at
	 * +0x10.  Print size + last ~320 bytes so the marker diagnostics
	 * (which happen late in boot) are visible without dumpram. */
	{
		volatile uint32_t *h = (volatile uint32_t *)0x47F00800u;
		if (h[0] == 0x554C4F47u) {
			volatile char *d = (volatile char *)0x47F00810u;
			uint32_t pos = h[1], start, i;
			static char lb[321];
			if (pos > 0x7F0)
				pos = 0;
			start = pos > 320 ? pos - 320 : 0;
			for (i = start; i < pos; i++) {
				char ch = d[i];
				lb[i - start] =
					(ch >= 32 && ch < 127) ? ch : '.';
			}
			lb[pos - start] = 0;
			printk(KERN_NOTICE, "XNU-ULOG n=%u tail:\n%s\n",
			       pos, lb);
		}
	}
	return 0;
#endif
}

/* Init-stage progress bands: draw a colored band near the bottom of the
 * screen for each main() step. Independent of wave_boot_marker (XNU entry,
 * still disabled) and works before the text console exists -- reads FIMD
 * directly like wave_boot_marker does. Defensive: bails on bad geometry. */
void wave_init_bar(unsigned int step)
{
	return;				/* console-only mode: no init-stage lines */
	static const unsigned int fb_off[5] = { 0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0 };
	volatile unsigned int *vt =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	unsigned int width = (*vt & 0x7FF) + 1;
	unsigned int height = ((*vt >> 11) & 0x7FF) + 1;
	unsigned int window, wincon = 0, fb_base = 0, stride = 0, bpp = 0;
	unsigned int x, y, y0;
	volatile unsigned char *fb;

	for (window = 0; window < 5; window++) {
		wincon = *(volatile unsigned int *)(unsigned long)
			(FIMD_WINCON0 + window * 4);
		if (wincon & 1)
			break;
	}
	if (window == 5)
		return;
	fb_base = *(volatile unsigned int *)(unsigned long)
		(FIMD_BASE + fb_off[window]);
	stride = (*(volatile unsigned int *)(unsigned long)
		  (FIMD_VIDW00ADD2 + window * 4) & 0x1FFF) +
		 ((*(volatile unsigned int *)(unsigned long)
		   (FIMD_VIDW00ADD2 + window * 4) >> 13) & 0x1FFF);
	switch ((wincon >> 2) & 0xF) {
	case 0x5: case 0x7: bpp = 2; break;
	case 0x8: case 0xB: bpp = 4; break;
	default: return;
	}
	/* sanity: fb_base comes straight from the FIMD window register, so it
	 * is authoritative - do NOT bound it to the XNU RAM window (the panel
	 * buffer lives far above it, e.g. 0x57E05000).  stride/height do the
	 * real sanity work. */
	if (!fb_base || (fb_base & 0x3) ||
	    !stride || stride < width * bpp || stride > 8192 ||
	    height < 64 || height > MAX_FB_HEIGHT)
		return;

	/* stack bands upward from the bottom: step0 lowest, ~6px pitch */
	if (height <= (unsigned)(10 + step * 6))
		return;
	y0 = height - 10 - step * 6;
	fb = (volatile unsigned char *)(unsigned long)fb_base;
	for (y = y0; y < y0 + 3 && y < height; y++)
		for (x = 0; x < width; x++) {
			volatile unsigned char *px = fb + y * stride + x * bpp;
			if (bpp == 2)
				*(volatile unsigned short *)px = 0x07E0; /* green */
			else
				*(volatile unsigned int *)px = 0xFF00FF00;
		}
}

/* Single wide horizontal bar at mid-screen in the given 0xRRGGBB colour.
 * Each caller overwrites it, so the LAST colour painted is the last stage
 * reached - one glance localises a hang inside arch_load_kernel_xnu. */
void wave_kmark(unsigned int rgb)
{
	static const unsigned int fb_off[5] = { 0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0 };
	volatile unsigned int *vt =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	unsigned int width = (*vt & 0x7FF) + 1;
	unsigned int height = ((*vt >> 11) & 0x7FF) + 1;
	unsigned int window, wincon = 0, fb_base = 0, stride = 0, bpp = 0;
	unsigned int x, y;
	volatile unsigned char *fb;

	for (window = 0; window < 5; window++) {
		wincon = *(volatile unsigned int *)(unsigned long)
			(FIMD_WINCON0 + window * 4);
		if (wincon & 1)
			break;
	}
	if (window == 5)
		return;
	fb_base = *(volatile unsigned int *)(unsigned long)
		(FIMD_BASE + fb_off[window]);
	stride = (*(volatile unsigned int *)(unsigned long)
		  (FIMD_VIDW00ADD2 + window * 4) & 0x1FFF) +
		 ((*(volatile unsigned int *)(unsigned long)
		   (FIMD_VIDW00ADD2 + window * 4) >> 13) & 0x1FFF);
	switch ((wincon >> 2) & 0xF) {
	case 0x5: case 0x7: bpp = 2; break;
	case 0x8: case 0xB: bpp = 4; break;
	default: return;
	}
	if (!fb_base || (fb_base & 0x3) ||
	    !stride || stride < width * bpp || stride > 8192 ||
	    height < 64 || height > MAX_FB_HEIGHT)
		return;

	fb = (volatile unsigned char *)(unsigned long)fb_base;
	for (y = height / 2 - 4; y < height / 2 + 4 && y < height; y++)
		for (x = 0; x < width; x++) {
			volatile unsigned char *px = fb + y * stride + x * bpp;
			if (bpp == 2) {
				unsigned int r5 = ((rgb >> 16) & 0xFF) >> 3;
				unsigned int g6 = ((rgb >> 8) & 0xFF) >> 2;
				unsigned int b5 = (rgb & 0xFF) >> 3;
				*(volatile unsigned short *)px =
					(r5 << 11) | (g6 << 5) | b5;
			} else {
				*(volatile unsigned int *)px =
					0xFF000000 | rgb;
			}
		}
}

/* XNU early-boot progress: each wave_xnu_* marker calls this once; it
 * repaints a 16-cell strip across the top of the panel with one more cell
 * lit per call.  The rightmost lit cell = furthest XNU stage reached. */
void wave_kprog(void)
{
	static const unsigned int fb_off[5] = { 0x00A0, 0x00A8, 0x00B0, 0x00B8, 0x00C0 };
	static unsigned int n;
	volatile unsigned int *vt =
		(volatile unsigned int *)(unsigned long)FIMD_VIDTCON2;
	unsigned int width = (*vt & 0x7FF) + 1;
	unsigned int height = ((*vt >> 11) & 0x7FF) + 1;
	unsigned int window, wincon = 0, fb_base = 0, stride = 0, bpp = 0;
	unsigned int i, cx, x, y, cellw;
	volatile unsigned char *fb;

	for (window = 0; window < 5; window++) {
		wincon = *(volatile unsigned int *)(unsigned long)
			(FIMD_WINCON0 + window * 4);
		if (wincon & 1)
			break;
	}
	if (window == 5)
		return;
	fb_base = *(volatile unsigned int *)(unsigned long)
		(FIMD_BASE + fb_off[window]);
	stride = (*(volatile unsigned int *)(unsigned long)
		  (FIMD_VIDW00ADD2 + window * 4) & 0x1FFF) +
		 ((*(volatile unsigned int *)(unsigned long)
		   (FIMD_VIDW00ADD2 + window * 4) >> 13) & 0x1FFF);
	switch ((wincon >> 2) & 0xF) {
	case 0x5: case 0x7: bpp = 2; break;
	case 0x8: case 0xB: bpp = 4; break;
	default: return;
	}
	if (!fb_base || (fb_base & 0x3) ||
	    !stride || stride < width * bpp || stride > 8192 ||
	    height < 64 || height > MAX_FB_HEIGHT)
		return;

	n++;
	if (n > 12)
		n = 12;
	fb = (volatile unsigned char *)(unsigned long)fb_base;
	/* numbered progress: 12 possible slots across the upper-third; the
	 * first n are painted as SEPARATED green squares (unlit slots left
	 * black).  Count the green squares = XNU stage reached. */
	{
		unsigned int slotw = width / 12;
		unsigned int i, sx, ex, y;
		for (i = 0; i < n; i++) {
			sx = i * slotw + 3;
			ex = (i + 1) * slotw - 3;
			for (x = sx; x < ex && x < width; x++)
				for (y = height / 4; y < height / 4 + 18 &&
				     y < height; y++) {
					volatile unsigned char *px =
						fb + y * stride + x * bpp;
					if (bpp == 2)
						*(volatile unsigned short *)px =
							0x07E0;
					else
						*(volatile unsigned int *)px =
							0xFF00FF00;
				}
		}
	}
	(void)i; (void)cx; (void)x; (void)y; (void)cellw;
}

struct board_data board_ops = {
	.name = "samsung-wave-gt-s8500",
	.ops = {
		.early_init = wave_init,
	},
};
