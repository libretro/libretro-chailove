/*
 * The PS4 libc++ calls isascii() from its locale code, but the PS4 libc has no
 * isascii(), so linking RetroArch fails without this.
 */
int isascii(int c) {
	return (c & ~0x7f) == 0;
}
