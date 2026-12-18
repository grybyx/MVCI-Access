#!/bin/sh
# Paket bauen: PRISM=<entpacktes prism-windows-x64> ./package.sh <version>
set -e
V=$1; R=$(cd "$(dirname "$0")" && pwd); P=$R/dist/pkg; PR="${PRISM:-$R/../thirdparty/prism}"
B="$P/MVCI/Binaries/Win64"; M="$B/MvCInfiniteAccess"
rm -rf "$P" && mkdir -p "$M/licenses/prism"
cp "$R/build/xinput1_3.dll" "$B/"
cp "$R/build/MvCInfiniteAccessSpeech.exe" "$R/build/MvCInfiniteAccessSpeech64.exe" "$PR/dynamic/release/bin/prism.dll" "$M/"
cp -r "$PR/LICENSES" "$PR/NOTICE" "$M/licenses/prism/"
python3 - "$R" "$P" "$M" <<'PY'
import sys
R,P,M=sys.argv[1:4]
def w(src,dst,enc):
    s=open(src,encoding='utf-8-sig').read().replace('\r\n','\n').replace('\n','\r\n')
    open(dst,'w',encoding=enc,newline='').write(s)
w(R+'/dist_src/MvCInfiniteAccess_README.txt',P+'/MvCInfiniteAccess_README.txt','utf-8-sig')
w(R+'/dist_src/MvCInfiniteAccess_Daten_sammeln.bat',P+'/MvCInfiniteAccess_Daten_sammeln.bat','ascii')
w(R+'/LICENSE',M+'/LICENSE.txt','utf-8')
w(R+'/dist_src/THIRD_PARTY_NOTICES.txt',M+'/THIRD_PARTY_NOTICES.txt','utf-8')
PY
cd "$P" && rm -f "$R/dist/MvCInfiniteAccess_$V.zip" && zip -qr9 "$R/dist/MvCInfiniteAccess_$V.zip" .
cd "$R" && rm -f "dist/MvCInfiniteAccess_${V}_Quellcode.zip" && zip -qr9 "dist/MvCInfiniteAccess_${V}_Quellcode.zip" src dist_src build.sh package.sh LICENSE
