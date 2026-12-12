@echo off
rem SPDX-FileCopyrightText: (C) 2016-2021 Jeremiah Orians
rem SPDX-FileCopyrightText: (C) 2026 Gavin John
rem SPDX-FileCopyrightText: (C) 2026 Novavero AI Inc.
rem
rem SPDX-License-Identifier: GPL-3.0-or-later
rem
rem Build the chain, each link with the link below it.  Upstream drives the
rem equivalent sequence with kaem, a shell it has to bootstrap first; Windows
rem always has cmd.exe, so there is nothing to bootstrap here.

setlocal
set HERE=%~dp0
set ART=%HERE%artifact
set SEED=%HERE%..\bootstrap-seeds\PE32\i386\hex0-seed.exe
if not exist "%ART%" mkdir "%ART%"

rem Phase-0  hex0 from the seed, which has to reproduce the seed byte for byte
rem before anything is built with it.
"%SEED%" "%HERE%hex0_x86.hex0" "%ART%\hex0.exe" || goto :fail
fc /b "%SEED%" "%ART%\hex0.exe" >nul || goto :not_seed

rem Phase-1  hex1 adds single character labels
"%ART%\hex0.exe" "%HERE%hex1_x86.hex0" "%ART%\hex1.exe" || goto :fail

rem Phase-2  hex2 adds long labels and sized pointers, and so is a linker
"%ART%\hex1.exe" "%HERE%hex2_x86.hex1" "%ART%\hex2.exe" || goto :fail

rem Phase-2b catm removes the need for a shell to join files
"%ART%\hex2.exe" "%HERE%catm_x86.hex2" "%ART%\catm.exe" || goto :fail

rem Phase-3  M0, the macro assembler, is the first link built from several files:
rem the header stub, the shared Windows plumbing, and the program itself.
"%ART%\catm.exe" "%ART%\M0.hex2" "%HERE%PE32-i386.hex2" "%HERE%ntdll-i386.hex2" "%HERE%M0_x86.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\M0.hex2" "%ART%\M0.exe" || goto :fail

rem Phase-4  cc_x86, a compiler for the subset of C that M2-Planet is written in.
rem This is the last link written by hand; everything above it is compiled.
"%ART%\M0.exe" "%HERE%cc_x86.M1" "%ART%\cc_x86-0.hex2" || goto :fail
"%ART%\catm.exe" "%ART%\cc_x86.hex2" "%HERE%PE32-i386.hex2" "%HERE%ntdll-i386.hex2" "%ART%\cc_x86-0.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\cc_x86.hex2" "%ART%\cc_x86.exe" || goto :fail

rem Phase-5  M2-Planet, a C compiler with more of the language than cc_x86 has.
rem M2-Planet, a fork carrying two general fixes (see the README), and
rem M2libc\bootstrappable.c, unmodified, are vendored as git submodules.
rem From here on every program is C and links against M2libc's x86\windows
rem target: its bootstrap.c or the full library, its utf8.c, which turns the
rem UTF-16 of a Windows name into the UTF-8 of a C string and back, its
rem libc-core.M1, and its copies of the PE header and the ntdll plumbing the
rem links above are built with.
"%ART%\catm.exe" "%ART%\M2-0.c" ^
	"%HERE%..\M2libc\x86\windows\bootstrap.c" "%HERE%..\M2libc\x86\windows\utf8.c" ^
	"%HERE%..\M2-Planet\cc.h" "%HERE%..\M2libc\bootstrappable.c" ^
	"%HERE%..\M2-Planet\cc_globals.c" "%HERE%..\M2-Planet\cc_reader.c" "%HERE%..\M2-Planet\cc_strings.c" ^
	"%HERE%..\M2-Planet\cc_types.c" "%HERE%..\M2-Planet\cc_emit.c" "%HERE%..\M2-Planet\cc_core.c" ^
	"%HERE%..\M2-Planet\cc_macro.c" "%HERE%..\M2-Planet\cc.c" || goto :fail
"%ART%\cc_x86.exe" "%ART%\M2-0.c" "%ART%\M2-0.M1" || goto :fail
"%ART%\catm.exe" "%ART%\M2-0-0.M1" "%HERE%..\M2libc\x86\x86_defs.M1" "%HERE%..\M2libc\x86\windows\libc-core.M1" "%HERE%..\M2libc\x86\windows\libc-bootstrap.M1" "%ART%\M2-0.M1" || goto :fail
"%ART%\M0.exe" "%ART%\M2-0-0.M1" "%ART%\M2-0.hex2" || goto :fail
"%ART%\catm.exe" "%ART%\M2-0-0.hex2" "%HERE%..\M2libc\x86\windows\PE32-i386.hex2" "%HERE%..\M2libc\x86\windows\ntdll-i386.hex2" "%ART%\M2-0.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\M2-0-0.hex2" "%ART%\M2.exe" || goto :fail

rem Phase-6  M1-macro, a fuller assembler than M0: more label and pointer
rem widths, more architectures in one binary.  Compiled by M2 like any other
rem program; upstream also runs this stage's output through blood-elf first,
rem which adds an ELF symbol table and section headers so objdump and gdb can
rem read the result, and supplies the :ELF_end that --debug stops M2-Planet
rem emitting.  Without --debug, M2-Planet emits it itself and blood-elf has
rem nothing left to contribute but debugging information, so that step is
rem skipped and PE32-i386.hex2 stands in unchanged.  See the README: GNU Mes
rem builds and passes its own tests either way.
rem
rem M2-Planet always ends its output with :ELF_end, the label its ELF header
rem expects; PE32-i386.hex2 expects :PE_end.  pe-end-shim.M1 defines :PE_end at
rem that same address without touching M2-Planet's source.
"%ART%\M2.exe" --architecture x86 --bootstrap-mode ^
	-f "%HERE%..\M2libc\x86\windows\bootstrap.c" ^
	-f "%HERE%..\M2libc\x86\windows\utf8.c" ^
	-f "%HERE%..\M2libc\bootstrappable.c" ^
	-f "%HERE%..\mescc-tools\stringify.c" ^
	-f "%HERE%..\mescc-tools\M1-macro.c" ^
	-o "%ART%\M1-macro.M1" || goto :fail
"%ART%\catm.exe" "%ART%\M1-macro-0.M1" "%HERE%..\M2libc\x86\x86_defs.M1" "%HERE%..\M2libc\x86\windows\libc-core.M1" "%HERE%..\M2libc\x86\windows\libc-bootstrap.M1" "%ART%\M1-macro.M1" "%HERE%..\M2libc\x86\windows\pe-end-shim.M1" || goto :fail
"%ART%\M0.exe" "%ART%\M1-macro-0.M1" "%ART%\M1-macro.hex2" || goto :fail
"%ART%\catm.exe" "%ART%\M1-macro-0.hex2" "%HERE%..\M2libc\x86\windows\PE32-i386.hex2" "%HERE%..\M2libc\x86\windows\ntdll-i386.hex2" "%ART%\M1-macro.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\M1-macro-0.hex2" "%ART%\M1.exe" || goto :fail

rem Phase-7  hex2 from C.  The hand-written hex2 built everything up to here;
rem this one replaces it, and unlike that one it is not limited to a fixed
rem label table.  It needs the real preprocessor -- hex2.h says
rem "#define max_string 4096" where M1-macro.c used an enum -- so this stage
rem drops --bootstrap-mode, which in turn means the full M2libc rather than
rem M2libc\x86\windows\bootstrap.c: stdio.c's FILE and its buffering, standing
rem on the POSIX layer in M2libc\x86\windows\{unistd,fcntl,sys\stat}.c.  That
rem POSIX layer resolves ntdll routines by name (M2libc\x86\windows\ntdll.c's
rem __ntdll_resolve) rather than through ntdll-slots.h's fixed NT_* slots, so
rem this phase no longer needs that header at all -- resolve_all still fills
rem those slots in ntdll-i386.hex2 below for the hand-assembled stages that
rem still read them by name directly (fn_create and friends), unaffected.
"%ART%\M2.exe" --architecture x86 ^
	-D __windows__=1 ^
	-f "%HERE%..\M2libc\sys\types.h" ^
	-f "%HERE%..\M2libc\stddef.h" ^
	-f "%HERE%..\M2libc\sys\utsname.h" ^
	-f "%HERE%..\M2libc\x86\windows\utf8.c" ^
	-f "%HERE%..\M2libc\x86\windows\ntdll.c" ^
	-f "%HERE%..\M2libc\x86\windows\unistd.c" ^
	-f "%HERE%..\M2libc\x86\windows\process.c" ^
	-f "%HERE%..\M2libc\x86\windows\fcntl.c" ^
	-f "%HERE%..\M2libc\fcntl.c" ^
	-f "%HERE%..\M2libc\x86\windows\sys\stat.c" ^
	-f "%HERE%..\M2libc\ctype.c" ^
	-f "%HERE%..\M2libc\stdlib.c" ^
	-f "%HERE%..\M2libc\stdarg.h" ^
	-f "%HERE%..\M2libc\stdio.h" ^
	-f "%HERE%..\M2libc\stdio.c" ^
	-f "%HERE%..\M2libc\bootstrappable.c" ^
	-f "%HERE%..\mescc-tools\hex2.h" ^
	-f "%HERE%..\mescc-tools\hex2_linker.c" ^
	-f "%HERE%..\mescc-tools\hex2_word.c" ^
	-f "%HERE%..\mescc-tools\hex2.c" ^
	-o "%ART%\hex2_linker.M1" || goto :fail
"%ART%\catm.exe" "%ART%\hex2_linker-0.M1" "%HERE%..\M2libc\x86\x86_defs.M1" "%HERE%..\M2libc\x86\windows\libc-core.M1" "%HERE%..\M2libc\x86\windows\libc-full.M1" "%ART%\hex2_linker.M1" "%HERE%..\M2libc\x86\windows\pe-end-shim.M1" || goto :fail
"%ART%\M0.exe" "%ART%\hex2_linker-0.M1" "%ART%\hex2_linker.hex2" || goto :fail
"%ART%\catm.exe" "%ART%\hex2_linker-0.hex2" "%HERE%..\M2libc\x86\windows\PE32-i386.hex2" "%HERE%..\M2libc\x86\windows\ntdll-i386.hex2" "%ART%\hex2_linker.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\hex2_linker-0.hex2" "%ART%\hex2-new.exe" || goto :fail

rem Phase-8  kaem, the shell upstream drives this sequence with.  cmd.exe
rem drives it here, so nothing above needs kaem, but anything that builds on
rem the chain needs a scripting tool built from source, and kaem is the one
rem upstream's later stages are written for.  It compiles like hex2-new, plus
rem string.c, and __windows__ makes it start programs with spawn rather than
rem fork and read PATH the way Windows writes it.
"%ART%\M2.exe" --architecture x86 ^
	-D __windows__=1 ^
	-f "%HERE%..\M2libc\sys\types.h" ^
	-f "%HERE%..\M2libc\stddef.h" ^
	-f "%HERE%..\M2libc\sys\utsname.h" ^
	-f "%HERE%..\M2libc\x86\windows\utf8.c" ^
	-f "%HERE%..\M2libc\x86\windows\ntdll.c" ^
	-f "%HERE%..\M2libc\x86\windows\unistd.c" ^
	-f "%HERE%..\M2libc\x86\windows\process.c" ^
	-f "%HERE%..\M2libc\x86\windows\fcntl.c" ^
	-f "%HERE%..\M2libc\fcntl.c" ^
	-f "%HERE%..\M2libc\x86\windows\sys\stat.c" ^
	-f "%HERE%..\M2libc\ctype.c" ^
	-f "%HERE%..\M2libc\stdlib.c" ^
	-f "%HERE%..\M2libc\string.c" ^
	-f "%HERE%..\M2libc\stdarg.h" ^
	-f "%HERE%..\M2libc\stdio.h" ^
	-f "%HERE%..\M2libc\stdio.c" ^
	-f "%HERE%..\M2libc\bootstrappable.c" ^
	-f "%HERE%..\mescc-tools\Kaem\kaem.h" ^
	-f "%HERE%..\mescc-tools\Kaem\variable.c" ^
	-f "%HERE%..\mescc-tools\Kaem\kaem_globals.c" ^
	-f "%HERE%..\mescc-tools\Kaem\kaem.c" ^
	-o "%ART%\kaem.M1" || goto :fail
"%ART%\catm.exe" "%ART%\kaem-0.M1" "%HERE%..\M2libc\x86\x86_defs.M1" "%HERE%..\M2libc\x86\windows\libc-core.M1" "%HERE%..\M2libc\x86\windows\libc-full.M1" "%ART%\kaem.M1" "%HERE%..\M2libc\x86\windows\pe-end-shim.M1" || goto :fail
"%ART%\M0.exe" "%ART%\kaem-0.M1" "%ART%\kaem.hex2" || goto :fail
"%ART%\catm.exe" "%ART%\kaem-0.hex2" "%HERE%..\M2libc\x86\windows\PE32-i386.hex2" "%HERE%..\M2libc\x86\windows\ntdll-i386.hex2" "%ART%\kaem.hex2" || goto :fail
"%ART%\hex2.exe" "%ART%\kaem-0.hex2" "%ART%\kaem.exe" || goto :fail

echo Built: hex0 hex1 hex2 catm M0 cc_x86 M2 M1 hex2-new kaem
exit /b 0

:not_seed
echo hex0.exe is not the seed
:fail
echo BUILD FAILED
exit /b 1
