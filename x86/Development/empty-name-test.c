/* SPDX-FileCopyrightText: (C) 2026 Novavero AI Inc.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission under GNU GPL version 3 section 7:
 * see LICENSE.EXCEPTION in the root of this project.
 *
 * open_file in ntdll-i386.hex2 asks RtlDosPathNameToNtPathName_U for the NT
 * path of the name it is given, and a name that has none, an empty one among
 * them, has to open nothing: not the file the call before it opened, whose
 * NT path is still where the next one would have gone.  This program makes
 * kept.txt, holding a line, and then asks fopen for "" to write and to read.
 *
 * It exits 0 when neither open gave a file, and 1 when either did or kept.txt
 * could not be made.  CI then checks that kept.txt still holds its line.
 *
 * Built by the chain's CI with --bootstrap-mode on bootstrap.c, as M1 is, so
 * that fopen is __open in libc-core.M1 handing the name to open_file. */
#include <stdio.h>

int main()
{
	FILE* f;

	f = fopen("kept.txt", "w");
	if(NULL == f) return 1;
	fputs("kept\n", f);
	fclose(f);

	if(NULL != fopen("", "w")) return 1;
	if(NULL != fopen("", "r")) return 1;
	return 0;
}
