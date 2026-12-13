#!/usr/bin/env bash
# Use the console UI and original window manager. Only the two file lookup
# backends use TERMWAVE_SINGLE, never src/ui.cpp or src/dialog.cpp.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=build-terminal
lib=build-mingw
mkdir -p "$dir"
cxx=x86_64-w64-mingw32-g++-posix
flags="-O2 -std=c++23 -DNDEBUG -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -Iinclude -Ithird_party -Ithird_party/ftxui/include -Isrc -Ibuild-terminal"
if [[ "${1:-}" != --link ]]; then
  cmake --build "$lib" --target termwave -j "${JOBS:-4}"
  python3 scripts/terminal-assets.py
  (cd "$dir" && x86_64-w64-mingw32-windres --preprocessor=x86_64-w64-mingw32-gcc-posix --preprocessor-arg=-E --preprocessor-arg=-xc -i assets.rc -O coff -o assets.res)
  "$cxx" $flags -Dwmain=termwave_console_main -c src/main.cpp -o "$dir"/main.o
  "$cxx" $flags -c src/single/terminal_entry.cpp -o "$dir"/terminal_entry.o
  "$cxx" $flags -c src/single/resources.cpp -o "$dir"/resources.o
  for component in m4a_backend online_io; do
    "$cxx" $flags -DTERMWAVE_SINGLE -c src/$component.cpp -o "$dir"/$component.o
  done
fi
"$cxx" -mconsole -municode -static -s -Wl,-Map,"$dir"/console.map -o "$dir/TermWave-Terminal.exe" \
  "$dir"/{main,terminal_entry,resources,m4a_backend,online_io}.o "$dir"/assets.res \
  "$lib"/CMakeFiles/termwave.dir/src/ui.cpp.obj \
  "$lib"/libtermwave_{audio,online}.a "$lib"/third_party/ftxui/libftxui-{component,dom,screen}.a \
  "$lib"/libtermwave_{media,core}.a "$lib"/third_party/taglib/taglib/libtag.a \
  -lbcrypt -lwinhttp -lole32 -lshell32 -luuid -luser32 -lgdi32 -loleaut32
