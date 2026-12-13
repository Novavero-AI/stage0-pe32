/* SPDX-FileCopyrightText: (C) 2026 Novavero AI Inc.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional permission under GNU GPL version 3 section 7:
 * see LICENSE.EXCEPTION in the root of this project.
 *
 * waitpid in M2libc/x86/windows/process.c gives the status word POSIX does:
 * a child that exited is reported as exited, with its code, and one that
 * crashed as killed by a signal.  This program is both the child and the
 * parent:
 *
 *   wait-test die HOW                  end by the fault HOW names: null, a
 *                                      write through a null pointer;
 *                                      illegal, an instruction no x86 has;
 *                                      divide, an integer division by zero;
 *                                      overflow, INT_MIN divided by -1, whose
 *                                      quotient no int holds; stack, a
 *                                      function that calls itself until the
 *                                      stack runs out; breakpoint, an int3
 *                                      with no debugger to take it
 *   wait-test exit N                   exit with N, any 32-bit number, in
 *                                      decimal or as 0x and hex digits
 *   wait-test become PROGRAM ARG...    execve PROGRAM with the ARGs
 *   wait-test expect STATUS ANSWER PROGRAM ARG...
 *                                      start PROGRAM with the ARGs twice:
 *                                      once with __spawn, for waitpid to
 *                                      give the status word STATUS, and once
 *                                      with spawn, which has to answer
 *                                      ANSWER
 *   wait-test handles N PROGRAM ARG... start PROGRAM with the ARGs through
 *                                      spawn once, and then N times more,
 *                                      which have to leave this process
 *                                      holding as many handles as the first
 *                                      left it
 *
 * expect and handles exit 0 when they got what they expected and 1 when they
 * did not, saying what they got on stdout; any mode exits 2 when its
 * arguments are wrong.
 *
 * Built and run by the chain's CI against the full M2libc and libc-full.M1;
 * the step there lists the files it compiles with. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* ud2, which x86 keeps undefined so that it always faults. */
void illegal_instruction()
{
	asm("'0F0B'");
}

/* int3, the breakpoint a debugger plants. */
void breakpoint()
{
	asm("'CC'");
}

/* Calls itself for as long as there is stack to call with. */
int recurse(int depth)
{
	return recurse(depth + 1) + 1;
}

int die(char* how)
{
	int* nowhere;
	int zero;
	int least;
	int minus_one;

	if(match("null", how))
	{
		nowhere = NULL;
		nowhere[0] = 1;
	}
	if(match("illegal", how)) illegal_instruction();
	if(match("breakpoint", how)) breakpoint();
	if(match("divide", how))
	{
		/* M2-Planet folds no constants, so this divides when it runs. */
		zero = 0;
		return 1 / zero;
	}
	if(match("overflow", how))
	{
		least = 0x80000000;
		minus_one = -1;
		return least / minus_one;
	}
	if(match("stack", how)) return recurse(0);
	return 2;
}

void say(char* what, int n)
{
	fputs(what, stdout);
	fputs(int2str(n, 10, TRUE), stdout);
	fputc('\n', stdout);
}

int expect(int status, int answer, char** args)
{
	int pid;
	int* got;
	int answered;

	pid = __spawn(args[0], args, NULL);
	if(0 >= pid)
	{
		fputs("__spawn failed\n", stdout);
		return 1;
	}
	got = calloc(1, 4);
	if(0 > waitpid(pid, got, 0))
	{
		fputs("waitpid failed\n", stdout);
		return 1;
	}
	answered = spawn(args[0], args, NULL);

	if((status == got[0]) && (answer == answered)) return 0;
	say("waitpid gave the status ", got[0]);
	say("and spawn answered ", answered);
	return 1;
}

/* How many handles this process holds, or -1. */
int handle_count()
{
	int (*NtQueryInformationProcess)(int, int, int, int, int);
	int* count;
	int n;

	NtQueryInformationProcess = __ntdll_resolve("NtQueryInformationProcess");
	count = calloc(1, 4);
	/* forwards: NtQueryInformationProcess(NtCurrentProcess,
	 *                                     ProcessHandleCount, count, 4, NULL) */
	n = -1;
	if(0 == NtQueryInformationProcess(0, 4, count, 20, -1)) n = count[0];
	free(count);
	return n;
}

/* The first spawn may leave something ntdll keeps for the rest of the
 * process, so the count is taken after it. */
int handles(int times, char** args)
{
	int before;
	int after;
	int i;

	if(0 != spawn(args[0], args, NULL)) return 1;
	before = handle_count();
	i = 0;
	while(i < times)
	{
		if(0 != spawn(args[0], args, NULL)) return 1;
		i = i + 1;
	}
	after = handle_count();
	if((0 <= before) && (before == after)) return 0;
	say("handles after one spawn: ", before);
	say("and after the rest: ", after);
	return 1;
}

int main(int argc, char** argv)
{
	if(3 > argc) return 2;
	if(match("die", argv[1])) return die(argv[2]);
	if(match("exit", argv[1])) exit(strtoint(argv[2]));
	if(match("become", argv[1]))
	{
		execve(argv[2], &argv[2], NULL);
		return 1;
	}
	if(match("handles", argv[1]))
	{
		if(4 > argc) return 2;
		return handles(strtoint(argv[2]), &argv[3]);
	}
	if(match("expect", argv[1]))
	{
		if(5 > argc) return 2;
		return expect(strtoint(argv[2]), strtoint(argv[3]), &argv[4]);
	}
	return 2;
}
