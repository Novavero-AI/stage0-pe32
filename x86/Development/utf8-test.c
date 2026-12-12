/* SPDX-FileCopyrightText: (C) 2026 Novavero AI Inc.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission under GNU GPL version 3 section 7:
 * see LICENSE.EXCEPTION in the root of this project.
 *
 * A C string here is UTF-8 and Windows keeps every name in UTF-16, and
 * M2libc/x86/windows/utf8.c converts between them.  This program does one
 * thing with the names it is given and leaves what came of it where its
 * caller can look, since only something that reaches the files through Win32
 * can say whether the file named is the file meant:
 *
 *   utf8-test show OUT ARG...          write each ARG and a newline to the
 *                                      file OUT, then the value UTF8_TEST has
 *                                      in the environment and a newline: the
 *                                      bytes this process was handed
 *   utf8-test list OUT PREFIX          write each entry of the environment
 *                                      that starts with PREFIX, and a
 *                                      newline, to the file OUT
 *   utf8-test read NAME                copy the file NAME to stdout
 *   utf8-test write NAME TEXT          make the file NAME, holding TEXT
 *   utf8-test enter DIR OUT            make the directory DIR, change to it,
 *                                      and write the working directory to
 *                                      the file OUT, which lands inside it
 *   utf8-test spawn VALUE PROGRAM ARG...
 *                                      run PROGRAM with the ARGs, in this
 *                                      environment with UTF8_TEST=VALUE
 *                                      added, and exit 0 if it exited 0
 *   utf8-test refuse HEX               take the bytes HEX spells, two digits
 *                                      a byte, as a name that is not UTF-8,
 *                                      and exit 0 only if every call that
 *                                      takes a name fails for it: as a file
 *                                      to open, test, change into, mark,
 *                                      remove or make, and as a program, an
 *                                      argument and an environment entry to
 *                                      start a child with
 *
 * It exits 0 when what it was asked for worked, 1 when it did not and 2 when
 * the arguments are wrong.
 *
 * Built and run by the chain's CI against the full M2libc and libc-full.M1;
 * the step there lists the files it compiles with. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>

int length(char* s)
{
	int n;

	n = 0;
	while(0 != s[n]) n = n + 1;
	return n;
}

/* a and then b, in memory of its own. */
char* join(char* a, char* b)
{
	char* out;
	int n;
	int i;

	n = length(a);
	out = calloc(n + length(b) + 1, 1);
	i = 0;
	while(0 != a[i])
	{
		out[i] = a[i];
		i = i + 1;
	}
	i = 0;
	while(0 != b[i])
	{
		out[n + i] = b[i];
		i = i + 1;
	}
	return out;
}

/* Whether s starts with prefix. */
int starts(char* s, char* prefix)
{
	int i;

	i = 0;
	while((0 != prefix[i]) && (prefix[i] == s[i])) i = i + 1;
	return 0 == prefix[i];
}

/* What UTF8_TEST is set to in envp, or NULL if it is not set. */
char* test_value(char** envp)
{
	char* name;
	int i;

	name = "UTF8_TEST=";
	i = 0;
	while(NULL != envp[i])
	{
		if(starts(envp[i], name)) return envp[i] + length(name);
		i = i + 1;
	}
	return NULL;
}

int show(char* out, char** args, char** envp)
{
	FILE* f;
	char* value;
	int i;

	f = fopen(out, "w");
	if(NULL == f) return 1;

	i = 0;
	while(NULL != args[i])
	{
		fputs(args[i], f);
		fputc('\n', f);
		i = i + 1;
	}

	value = test_value(envp);
	if(NULL != value) fputs(value, f);
	fputc('\n', f);
	fclose(f);
	return 0;
}

int list(char* out, char* prefix, char** envp)
{
	FILE* f;
	int i;

	f = fopen(out, "w");
	if(NULL == f) return 1;

	i = 0;
	while(NULL != envp[i])
	{
		if(starts(envp[i], prefix))
		{
			fputs(envp[i], f);
			fputc('\n', f);
		}
		i = i + 1;
	}
	fclose(f);
	return 0;
}

int read_file(char* name)
{
	FILE* f;
	int c;

	f = fopen(name, "r");
	if(NULL == f) return 1;

	c = fgetc(f);
	while(EOF != c)
	{
		fputc(c, stdout);
		c = fgetc(f);
	}
	fclose(f);
	return 0;
}

int write_file(char* name, char* text)
{
	FILE* f;

	f = fopen(name, "w");
	if(NULL == f) return 1;
	fputs(text, f);
	fclose(f);
	return 0;
}

int enter(char* dir, char* out)
{
	char* cwd;

	if(0 != mkdir(dir, 0755)) return 1;
	if(0 != chdir(dir)) return 1;
	cwd = get_current_dir_name();
	if(NULL == cwd) return 1;
	return write_file(out, cwd);
}

int spawn_with(char* value, char** args, char** envp)
{
	char** child;
	int n;
	int i;

	n = 0;
	while(NULL != envp[n]) n = n + 1;

	child = calloc(n + 2, sizeof(char*));
	i = 0;
	while(i < n)
	{
		child[i] = envp[i];
		i = i + 1;
	}
	child[n] = join("UTF8_TEST=", value);

	if(0 != spawn(args[0], args, child)) return 1;
	return 0;
}

/* What a hexadecimal digit stands for, or -1. */
int digit(int c)
{
	if((c >= '0') && (c <= '9')) return c - '0';
	if((c >= 'A') && (c <= 'F')) return c - 'A' + 10;
	if((c >= 'a') && (c <= 'f')) return c - 'a' + 10;
	return -1;
}

/* The bytes hex spells, as a string, or NULL if it is not pairs of digits. */
char* bytes(char* hex)
{
	char* out;
	int high;
	int low;
	int i;

	out = calloc((length(hex) / 2) + 1, 1);
	i = 0;
	while(0 != hex[2 * i])
	{
		high = digit(hex[2 * i]);
		low = digit(hex[(2 * i) + 1]);
		if((0 > high) || (0 > low)) return NULL;
		out[i] = (16 * high) + low;
		i = i + 1;
	}
	return out;
}

/* Every call fails, or this returns 1 at the first that does not.  The calls
 * that change nothing come first, so that a name taken for some other file's
 * is caught before that file is removed or emptied. */
int refuse(char* self, char* name)
{
	char** argv;
	char** envp;

	if(NULL != fopen(name, "r")) return 1;
	if(0 == access(name, F_OK)) return 1;
	if(0 == chdir(name)) return 1;
	if(0 == chmod(name, 0755)) return 1;
	if(0 == unlink(name)) return 1;
	if(0 == mkdir(name, 0755)) return 1;
	if(NULL != fopen(name, "w")) return 1;

	/* As the program to start, as an argument to this one, and as an
	 * entry in the environment it would be given. */
	argv = calloc(3, sizeof(char*));
	argv[0] = name;
	if(0 < __spawn(name, argv, NULL)) return 1;

	argv[0] = self;
	argv[1] = name;
	if(0 < __spawn(self, argv, NULL)) return 1;

	argv[1] = NULL;
	envp = calloc(2, sizeof(char*));
	envp[0] = name;
	if(0 < __spawn(self, argv, envp)) return 1;
	return 0;
}

int main(int argc, char** argv, char** envp)
{
	char* name;

	if(2 > argc) return 2;

	if(match("show", argv[1]))
	{
		if(3 > argc) return 2;
		return show(argv[2], &argv[3], envp);
	}
	if(match("list", argv[1]))
	{
		if(4 != argc) return 2;
		return list(argv[2], argv[3], envp);
	}
	if(match("read", argv[1]))
	{
		if(3 != argc) return 2;
		return read_file(argv[2]);
	}
	if(match("write", argv[1]))
	{
		if(4 != argc) return 2;
		return write_file(argv[2], argv[3]);
	}
	if(match("enter", argv[1]))
	{
		if(4 != argc) return 2;
		return enter(argv[2], argv[3]);
	}
	if(match("spawn", argv[1]))
	{
		if(4 > argc) return 2;
		return spawn_with(argv[2], &argv[3], envp);
	}
	if(match("refuse", argv[1]))
	{
		if(3 != argc) return 2;
		name = bytes(argv[2]);
		if(NULL == name) return 2;
		return refuse(argv[0], name);
	}
	return 2;
}
