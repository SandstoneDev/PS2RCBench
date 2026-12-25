/* PC side of the check: writes every case's code, table and description for check_gen.py */
#include <stdio.h>
#include <stdlib.h>
#include "../gen.h"
int main(int argc, char **argv)
{
	static uint32_t buf[CODE_BYTES / 4], table[TABLE_WORDS];
	(void)argc;
	for (int i = 0; i < case_count(); i++) {
		Case c;
		char p[512];
		case_build(i, buf, 0x08C00000u, table, &c);
		if (c.end > CODE_BYTES) return 1;
		snprintf(p, sizeof p, "%s/%03d.bin", argv[1], i);
		FILE *f = fopen(p, "wb");
		fwrite(table, 4, TABLE_WORDS, f);
		fwrite(buf, 1, c.end, f);
		fclose(f);
		printf("%d %s %s %u %u %u %u %u %u %u %u\n", i, c.group, c.name, c.p, c.q, c.entry, c.fixed, c.per_pass, c.sum, c.bytes, c.touched);
	}
	return 0;
}
