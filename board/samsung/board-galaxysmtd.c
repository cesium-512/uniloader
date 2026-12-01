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
