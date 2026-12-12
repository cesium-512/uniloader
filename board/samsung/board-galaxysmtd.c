/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Samsung Galaxy S GT-I9000 (galaxysmtd).
 *
 * The preceding bootloader must initialize UART2 and DRAM. No framebuffer or
 * peripheral setup is assumed here.
 */

#include <board.h>
#include <stdint.h>
#include <soc/exynos3110.h>

static volatile uint32_t *reg32(uint32_t address)
{
	return (volatile uint32_t *)(uintptr_t)address;
}

void uart_puts(const char *s)
{
	while (*s) {
		unsigned int timeout = 50000;

		while (!(*reg32(EXYNOS3110_UART2_BASE +
				EXYNOS3110_UART_UTRSTAT) &
			 EXYNOS3110_UART_TX_EMPTY)) {
			if (!--timeout)
				return;
		}
		*reg32(EXYNOS3110_UART2_BASE + EXYNOS3110_UART_UTXH) =
			(uint32_t)(uint8_t)*s++;
	}
}

static int galaxysmtd_init(void)
{
	return 0;
}

struct board_data board_ops = {
	.name = "samsung-galaxysmtd",
	.ops = {
		.early_init = galaxysmtd_init,
	},
	.quirks = 0,
};

#ifdef CONFIG_GALAXYSMTD_RECOVERY_DIAGNOSTIC
void galaxysmtd_show_recovery_diagnostic(void)
{
	/* XWJM2 SBL leaves its 480x800x32bpp scanout buffer at this address. */
	volatile uint32_t *framebuffer =
		(volatile uint32_t *)(uintptr_t)0x4ec00000;
	unsigned int y;

	for (y = 0; y < 800; y++) {
		unsigned int x;

		for (x = 0; x < 480; x++) {
			uint32_t pixel = (x / 120 + y / 200) % 2 ?
				0x00000000 : 0xffffffff;

			framebuffer[y * 480 + x] = pixel;
		}
	}
}
#endif
