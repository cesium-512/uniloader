// SPDX-License-Identifier: GPL-2.0-only

#include <board.h>

static int wave_init(void)
{
	return 0;
}

struct board_data board_ops = {
	.name = "samsung-wave-gt-s8500",
	.ops = {
		.early_init = wave_init,
	},
};
