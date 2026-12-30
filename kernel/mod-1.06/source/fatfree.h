/* mod: the search for a free cluster on FAT32, included by each copy of
   create_chain. FatFs asks get_fat for one cluster at a time, about 2.6 ms
   each here, so a card with a million clusters in use ahead of the first
   free one took most of an hour to make a file (issue 23). This reads the
   table a sector at a time and looks at its 128 entries in place.

   The cluster after scl that is free, going around once: 0 none,
   0xFFFFFFFF disk error. */
static DWORD fat_find_free (FATFS* fs, DWORD scl)
{
	DWORD ncl, left;
	UINT i;
	BYTE *p;

	ncl = scl;
	left = fs->fsize + 1;			/* every sector, and the first one again */
	while (left--) {
		ncl++;
		if (ncl >= fs->n_fatent) ncl = 2;
		if (move_window(fs, fs->fatbase + (ncl >> 7)) != FR_OK) return 0xFFFFFFFF;
		i = (UINT)ncl & 127;
		p = fs->win + i * 4;
		do {
			if (!(p[0] | p[1] | p[2] | (p[3] & 0x0F))) {
				ncl = (ncl & 0xFFFFFF80) | i;
				if (ncl < fs->n_fatent) return ncl;
				break;				/* past the last cluster: around to the start */
			}
			p += 4;
		} while (++i < 128);
		ncl |= 127;
	}
	return 0;
}
