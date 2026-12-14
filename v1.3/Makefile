# Builds dist/community.dll. Run through build.bat (it puts toolchain\llvm-mingw\bin on PATH and
# passes -j). Incremental: only .c files that changed (or whose headers changed) recompile.
#   mingw32-make clean   - delete obj/ for a full rebuild
# Recipes run in cmd.exe even when Git's sh.exe is on PATH.
SHELL := cmd.exe
.SHELLFLAGS := /c

CC      := i686-w64-mingw32-clang
WINDRES := llvm-windres

MH     := toolchain/minhook/src
MHSRC  := $(MH)/hook.c $(MH)/buffer.c $(MH)/trampoline.c $(MH)/hde/hde32.c
COMMUNITYSRC := community.c $(wildcard mods/*.c hooks/*.c tables/*.c)

# Object paths mirror the source tree, so equal basenames in different folders can't clash
MHOBJ  := $(patsubst $(MH)/%.c,obj/minhook/%.o,$(MHSRC))
COMMUNITYOBJ := $(patsubst %.c,obj/community/%.o,$(COMMUNITYSRC))
RESOBJ := obj/mods.res.o
OBJDIRS := $(sort $(dir $(MHOBJ) $(COMMUNITYOBJ)))

# -MMD -MP writes a .d file per object listing the headers it includes
DEPFLAGS := -MMD -MP
# MinHook (third-party) with default warnings, our code at -Wall -Wextra
MHFLAGS  := -Os -Itoolchain/minhook/include
COMMUNITYFLAGS := -Os -Wall -Wextra -Wno-missing-field-initializers -I. -Itoolchain/minhook/include
LIBS     := -luser32 -lgdi32 -ladvapi32 -luxtheme -lshell32 -lole32 -luuid -lcomctl32 -lshlwapi -lwinmm

.PHONY: all clean
all: dist/community.dll

dist/community.dll: community.def $(COMMUNITYOBJ) $(MHOBJ) $(RESOBJ) | dist
	@echo   LINK    $@
	@$(CC) -shared -static -s -o $@ community.def $(COMMUNITYOBJ) $(MHOBJ) $(RESOBJ) $(LIBS)

# Every object also depends on the Makefile, so changing flags rebuilds everything
obj/minhook/%.o: $(MH)/%.c Makefile | obj/.dirs
	@echo   CC      $<
	@$(CC) -c $(MHFLAGS) $(DEPFLAGS) -o $@ $<

obj/community/%.o: %.c Makefile | obj/.dirs
	@echo   CC      $<
	@$(CC) -c $(COMMUNITYFLAGS) $(DEPFLAGS) -o $@ $<

# windres has no dependency output: list what mods.rc pulls in by hand
$(RESOBJ): mods/mods.rc mods/mods.h mods/mods.manifest Makefile | obj/.dirs
	@echo   RC      $<
	@$(WINDRES) -I. -O coff $< $@

# All object folders are made by one recipe so parallel jobs never race on mkdir
obj/.dirs:
	@for %%d in ($(subst /,\,$(OBJDIRS))) do @if not exist %%d mkdir %%d
	@type nul > obj\.dirs

dist:
	@mkdir dist

clean:
	@if exist obj rmdir /s /q obj

-include $(MHOBJ:.o=.d) $(COMMUNITYOBJ:.o=.d)
