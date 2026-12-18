#!/bin/sh
# MvCInfiniteAccess bauen: xinput1_3.dll (x64, MinGW-w64), MvCInfiniteAccessSpeech.exe (Go 386, SAPI),
# MvCInfiniteAccessSpeech64.exe (Go amd64, Prism fuer OneCore und Screenreader).
# Umgebungsvariablen: OUT (Standard ./build), CXX, CC, GO
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
OUT="${OUT:-$ROOT/build}"
CXX="${CXX:-x86_64-w64-mingw32-g++}"
CC="${CC:-x86_64-w64-mingw32-gcc}"
GO="${GO:-go}"
D="$ROOT/src/dll"; M="$ROOT/src/mvci"; H="$ROOT/src/minhook/src"
mkdir -p "$OUT/obj"
W="-Wall -Wno-unused-function -Wno-unused-variable -Wno-missing-braces -Wno-class-memaccess -Wno-format -Wno-cast-function-type"
OBJS=""
for f in rt core input speech duck menu; do
  $CXX -std=c++20 -O2 -fno-strict-aliasing $W -c "$D/$f.cpp" -o "$OUT/obj/$f.o"; OBJS="$OBJS $OUT/obj/$f.o"
done
for f in game fight dump; do
  $CXX -std=c++20 -O2 -fno-strict-aliasing $W -I"$M/include" -I"$D" -c "$D/$f.cpp" -o "$OUT/obj/$f.o"; OBJS="$OBJS $OUT/obj/$f.o"
done
for f in unreal discovery menu_options selection collection mission combat story story_hud story_commands story_surfaces fight_announcements online_menus localization game_language; do
  [ "$OUT/obj/m_$f.o" -nt "$M/$f.cpp" ] && [ "$OUT/obj/m_$f.o" -nt "$M/include/mvci/unreal.hpp" ] || $CXX -std=c++20 -O2 -w -I"$M/include" -c "$M/$f.cpp" -o "$OUT/obj/m_$f.o"; OBJS="$OBJS $OUT/obj/m_$f.o"
done
for f in buffer hook trampoline hde/hde64; do
  o="$OUT/obj/h_$(basename $f).o"; $CC -O2 -w -c "$H/$f.c" -o "$o"; OBJS="$OBJS $o"
done
$CXX -shared -o "$OUT/xinput1_3.dll" $OBJS "$D/xinput1_3.def" -static -static-libgcc -static-libstdc++ -s \
  -Wl,-Map,"$OUT/xinput1_3.map" -lole32 -luser32 -lshell32 -lkernel32 -ladvapi32 -luuid
( cd "$ROOT/src/speech" && GOOS=windows GOARCH=386 CGO_ENABLED=0 "$GO" build -trimpath -ldflags "-s -w -H windowsgui" -o "$OUT/MvCInfiniteAccessSpeech.exe" . )
( cd "$ROOT/src/speech" && GOOS=windows GOARCH=amd64 CGO_ENABLED=0 "$GO" build -trimpath -ldflags "-s -w -H windowsgui" -o "$OUT/MvCInfiniteAccessSpeech64.exe" . )
echo "Fertig: $OUT"
