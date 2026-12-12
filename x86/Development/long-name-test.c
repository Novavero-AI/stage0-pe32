/* SPDX-FileCopyrightText: (C) 2026 Novavero AI Inc.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission under GNU GPL version 3 section 7:
 * see LICENSE.EXCEPTION in the root of this project.
 *
 * A path is 32767 UTF-16 units at most.  fopen in
 * M2libc/x86/windows/bootstrap.c opens a file through __open in
 * libc-core.M1, which converts the name into a buffer it keeps just below
 * envp, so a name longer than a path may be has to be refused, not converted
 * past the end of it:
 *
 *   long-name-test COUNT OUT           try to open a file named with COUNT
 *                                      letters, to read and to write, then
 *                                      write the value UTF8_TEST has in the
 *                                      environment and a newline to the file
 *                                      OUT
 *
 * It exits 0 when neither open gave a file and OUT was written, 1 when
 * either did or it was not, and 2 when the arguments are wrong.
 *
 * Built by the chain's CI with --bootstrap-mode, on bootstrap.c and
 * libc-bootstrap.M1 as M1 is, since that C library's fopen is the one with
 * the buffer; the step there lists the files it compiles with. */
#include <stdlib.h>
#include <stdio.h>
#include "M2libc/bootstrappable.h"

/* What UTF8_TEST is set to in envp, or NULL if it is not set. */
char* test_value(char** envp)
{
	char* name;
	char* entry;
	int i;
	int at;

	name = "UTF8_TEST=";
	i = 0;
	while(NULL != envp[i])
	{
		entry = envp[i];
		at = 0;
		while((0 != name[at]) && (name[at] == entry[at])) at = at + 1;
		if(0 == name[at]) return entry + at;
		i = i + 1;
	}
	return NULL;
}

int main(int argc, char** argv, char** envp)
{
	int count;
	char* name;
	char* value;
	FILE* out;
	int i;

	if(3 != argc) return 2;

	count = strtoint(argv[1]);
	name = calloc(count + 1, 1);
	i = 0;
	while(i < count)
	{
		name[i] = 'a';
		i = i + 1;
	}

	if(NULL != fopen(name, "r")) return 1;
	if(NULL != fopen(name, "w")) return 1;

	out = fopen(argv[2], "w");
	if(NULL == out) return 1;
	value = test_value(envp);
	if(NULL != value) fputs(value, out);
	fputc('\n', out);
	fclose(out);
	return 0;
}
