#!/bin/bash
# OpenBOR PS4 - build recipe / recette de compilation
#
# Needs / il faut :
#   - Linux (or WSL) with git, python3, bash
#   - the PacBrew PS4 toolchain (OpenOrbis + portlibs) in $OO (default /opt/pacbrew/ps4/openorbis),
#     with SDL2 (PS4 port), libpng16, zlib, libogg, libvorbis, libvorbisfile, libsamplerate
#     (https://github.com/PacBrew/pacbrew-packages)
#
# Usage : bash build.sh            -> build/autonome/eboot.bin (standalone app)
#         VARIANTS="lanceur" bash build.sh -> build/lanceur/eboot.bin (started by another app with rom=<path to .pak>)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OO=${OO:-/opt/pacbrew/ps4/openorbis}
SRC=${SRC:-$HERE/openbor}
B=${B:-$HERE/build}
JOBS=${JOBS:-$(nproc)}
VARIANTS=${VARIANTS:-autonome}
OPENBOR_COMMIT=541e59c5525b22f706c2d0260831fe07b7ab8b2e   # DCurrent/openbor, 2026-11-11
mkdir -p $B/logs

# 1. OpenBOR sources (engine folder only, ~50 MB)
if [ ! -d "$SRC/.git" ]; then
    git clone --filter=blob:none --sparse https://github.com/DCurrent/openbor.git "$SRC"
    git -C "$SRC" sparse-checkout set engine
fi
git -C "$SRC" checkout -q $OPENBOR_COMMIT
cd "$SRC"
git checkout -- engine
git clean -fdq engine
python3 "$HERE/patch/apply-patch.py" "$SRC/engine"
( cd engine && bash version.sh >/dev/null 2>&1 || true )
test -f engine/version.h

cat > $B/variante-autonome.h <<'H'
/* standalone app: OpenBOR module menu, data in /data/OpenBOR */
#define OBPS4_AUTONOME 1
H
cat > $B/variante-lanceur.h <<'H'
/* launcher mode: started with rom=<path to .pak>, returns to /app0/eboot.bin with retour=openbor.
   Change these two folders for your own launcher. */
#define OBPS4_DATA_DIR "/data/OpenBOR"
#define OBPS4_PAKS_DIR "/data/OpenBOR/Paks"
H

INC="-Iengine -Iengine/source -Iengine/source/gamelib -Iengine/source/gfxlib -Iengine/source/openborscript \
 -Iengine/source/pnglib -Iengine/source/preprocessorlib -Iengine/source/ramlib -Iengine/source/randlib \
 -Iengine/source/scriptlib -Iengine/source/tracelib2 -Iengine/source/webmlib -Iengine/sdl"
FILES=$( { ls engine/*.c; find engine/source -name '*.c' | grep -v -E 'tes|/webmlib/'; ls engine/sdl/*.c | grep -v -E 'gl\.c$|video_ps4\.c$'; } | sort )

for V in $VARIANTS; do
    OBJ=$B/obj-$V; OUT=$B/$V; mkdir -p $OBJ $OUT
    echo "== $V ($(echo "$FILES" | wc -l) files)"
    CFLAGS="--target=x86_64-pc-freebsd12-elf -D__PS4__ -D__OPENORBIS__ -D__ORBIS__ -DPS4 -D__BSD_VISIBLE -D_BSD_SOURCE \
 -fPIC -funwind-tables -isysroot $OO -isystem $OO/include -I$OO/usr/include -I$OO/usr/include/SDL2 -D_REENTRANT \
 -O2 -fsigned-char -std=gnu99 -w -DLINUX -DSDL=1 -DOBPS4_PS4 -DOV_EXCLUDE_STATIC_CALLBACKS -include $B/variante-$V.h"
    compile() {
        o=$OBJ/$(echo "$1" | tr '/' '_').o
        $OO/bin/clang $CFLAGS $INC -c "$1" -o "$o" 2>>$B/logs/compile-$V.log || { echo "FAILED $1" >> $B/logs/compile-$V.log; return 1; }
    }
    export -f compile; export OO CFLAGS INC OBJ B V
    : > $B/logs/compile-$V.log
    echo "$FILES" | xargs -P $JOBS -I{} bash -c 'compile {}' || true
    if grep -q '^FAILED' $B/logs/compile-$V.log; then grep -B3 '^FAILED\|error:' $B/logs/compile-$V.log | head -40; exit 1; fi

    OBJS=$(echo "$FILES" | while read f; do echo $OBJ/$(echo "$f" | tr '/' '_').o; done)
    LIBS="-L$OO/lib -L$OO/usr/lib -lSDL2 -lsamplerate -lvorbisfile -lvorbis -logg -lpng16 -lz -lm -lpthread \
 -lSceSystemService -lSceSysUtil -lSceSysmodule -lSceUserService -lSceAudioOut -lScePad -lSceVideoOut \
 -lkernel -lc -lclang_rt.builtins-x86_64 -lSceLibcInternal"
    # --wrap=malloc...: the toolchain's malloc reserves 2.5 GB of flexible memory at start-up, which the PS4 refuses;
    # obps4_malloc.c gives a heap in direct memory instead. --no-rosegment: one read-only+code segment.
    $OO/bin/ld.lld -m elf_x86_64 -pie --eh-frame-hdr --no-rosegment \
      --wrap=malloc --wrap=free --wrap=calloc --wrap=realloc --wrap=memalign --wrap=__memalign --wrap=posix_memalign \
      --script $OO/link.x -o $OUT/openbor.elf \
      --start-group $OO/lib/crt1.o $OO/lib/crti.o $OBJS $LIBS $OO/lib/crtn.o --end-group > $B/logs/link-$V.log 2>&1 \
      || { head -40 $B/logs/link-$V.log; exit 1; }
    # Plain homebrew identity (PAID 0x3800000000000011). The "system" identity makes sceVideoOutOpen kill the process.
    ( cd $OUT && rm -f eboot.bin openbor.oelf && OO_PS4_TOOLCHAIN=$OO $OO/bin/create-fself -in=openbor.elf -out=openbor.oelf \
      --eboot eboot.bin --paid 0x3800000000000011 > $B/logs/fself-$V.log 2>&1 ) || { cat $B/logs/fself-$V.log; exit 1; }
    ls -l $OUT/eboot.bin
done
echo "OK"
