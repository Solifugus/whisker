#!/usr/bin/env bash
#
# whisker on Linux: a window, a blit, a point.
#
#   ./run.sh                 320x172 at 3x -- the C5's panel
#   ./run.sh 1024 600 1      the P4's, at actual size
#   ./run.sh --input         a field and a keyboard; click the keys
#   ./run.sh --edit          fields you type into with the real keyboard (§5j)
#   ./run.sh --code [file]   a code editor: whisker's source widget (§5v)
#   ./run.sh --floor         a conference floor: whisker's world (§5q)
#   ./run.sh --dock          docked panes: drag one by its caption (§5ag)
#   ./run.sh --tabs          notes in tabs (§5ah)
#   ./run.sh --form          a form in cells (§5aq)
#   ./run.sh --client [host:]port [viewer]   a program served elsewhere (§5al)
#   ./run.sh --test          the contract, headless, with no person
#
# The pixels come from RV-9's own rasteriser, built from its tree through the
# stubs it keeps for the purpose, so this draws what the board draws. SDL puts
# the buffer in a window and says where you clicked.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RV9="${RV9:-$HOME/development/esp32/rv9}"
# RV-9 as committed, not as its working tree: RV-9's own session may be
# half way through a change (2026-11-16: a driver field half-added there
# broke every build here). RV9_WORKTREE=1 builds against the working tree.
RV9_SNAP=""
if [[ -z "${RV9_WORKTREE:-}" ]] && git -C "$RV9" rev-parse --verify HEAD >/dev/null 2>&1; then
	RV9_SNAP="$(mktemp -d)"
	git -C "$RV9" archive HEAD components tools modules | tar -x -C "$RV9_SNAP"
	RV9="$RV9_SNAP"
fi
OUT="${OUT:-/tmp/whisker-host}"
mkdir -p "$OUT/stub"
cp "$RV9/components/rv9_io/src"/{raster.c,raster.h,drv_svgwin.c,font.c,font.h} "$OUT/"
cp -r "$RV9/tools/hosttest/stub/." "$OUT/stub/"
[[ -n "$RV9_SNAP" ]] && rm -rf "$RV9_SNAP"         # copied: this script ends by exec
# The desktop's font beyond ASCII (design §5at): RV-9's driver reads <text>
# as UTF-8 and draws from font_wide.c when built with RV9_FONT_WIDE. Until
# RV-9 takes rv9-font.patch (docs/rv9-request-font.md) it is applied to the
# copy here; one that no longer applies leaves the window ASCII, as it was,
# and --test fails on it.
FONT=("$OUT/font.c")
if grep -q RV9_FONT_WIDE "$OUT/font.h" || patch -s -d "$OUT" -p4 <"$HERE/rv9-font.patch" >/dev/null 2>&1; then
	FONT=("$OUT/font.c" "$HERE/font_wide.c" -DRV9_FONT_WIDE)
else
	echo "run.sh: rv9-font.patch no longer applies to RV-9's driver -- the window draws ASCII only" >&2
	[[ "${1:-}" == "--test" ]] && exit 1
fi
INC=(-I"$OUT/stub" -I"$OUT" -I"$HERE" -I"$HERE/../../src")

if [[ "${1:-}" == "--test" ]]; then
	# every demo program opens and keeps running: one that refuses its own
	# panel exits at once -- demo.c did, unnoticed, from 2026-10-24 to 11-15
	for P in demo input edit code floor dock tabs form; do
		${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/whisker-$P" \
			"$HERE/$P.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
			"${INC[@]}" $(pkg-config --cflags --libs sdl2)
		A=(); [[ $P == code ]] && A=("$HERE/sample.bas")   # < > in it: RV-9 decodes them
		set +e
		SDL_VIDEODRIVER=dummy timeout 1 "$OUT/whisker-$P" "${A[@]}" >/dev/null 2>"$OUT/$P.err"
		rc=$?
		set -e
		if [[ $rc == 124 ]]; then echo "ok    $P.c opens its window and keeps running"
		else echo "FAIL  $P.c exited ($rc): $(head -1 "$OUT/$P.err")"; exit 1; fi
	done
	# a file with tab characters in it (§5ai): refused, and the editor gone,
	# until a memo had columns for one
	printf 'program tabs\n\tprint "indented by a tab"\n\tif 1 then\n\t\tprint "two"\n\tend if\nend program\n' > "$OUT/tabs.bas"
	set +e
	SDL_VIDEODRIVER=dummy timeout 1 "$OUT/whisker-code" "$OUT/tabs.bas" >/dev/null 2>"$OUT/tabs.err"
	rc=$?
	set -e
	if [[ $rc == 124 ]]; then echo "ok    code.c opens a file indented with tabs and keeps running"
	else echo "FAIL  code.c refused a file with tabs ($rc): $(head -1 "$OUT/tabs.err")"; exit 1; fi
	# the same file written on Windows, its lines ended \r\n (§5aj step 1)
	sed 's/$/\r/' "$OUT/tabs.bas" > "$OUT/tabs-crlf.bas"
	set +e
	SDL_VIDEODRIVER=dummy timeout 1 "$OUT/whisker-code" "$OUT/tabs-crlf.bas" >/dev/null 2>"$OUT/crlf.err"
	rc=$?
	set -e
	if [[ $rc == 124 ]]; then echo "ok    code.c opens a file with Windows line endings and keeps running"
	else echo "FAIL  code.c refused a CRLF file ($rc): $(head -1 "$OUT/crlf.err")"; exit 1; fi
	# characters this window cannot draw -- e-acute, an Escape -- shown as
	# markers, and a Latin-1 file decoded to them (§5aj)
	printf 'program caf\303\251\n\tprint "\033[1mbold"\nend program\n' > "$OUT/marks.bas"
	printf 'program caf\351\r\nend program\r\n' > "$OUT/marks-latin1.bas"
	for F in marks marks-latin1; do
		set +e
		SDL_VIDEODRIVER=dummy timeout 1 "$OUT/whisker-code" "$OUT/$F.bas" >/dev/null 2>"$OUT/$F.err"
		rc=$?
		set -e
		if [[ $rc == 124 ]]; then echo "ok    code.c opens $F.bas, what it cannot draw as markers, and keeps running"
		else echo "FAIL  code.c refused $F.bas ($rc): $(head -1 "$OUT/$F.err")"; exit 1; fi
	done
	${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/listertest" "$HERE/listertest.c" "${INC[@]}"
	"$OUT/listertest" || exit 1
	${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/textfiletest" "$HERE/textfiletest.c" "${INC[@]}"
	"$OUT/textfiletest" || exit 1
	# §5al: the code editor served, shown by whisker-client through a real
	# SSH tunnel (a private sshd on 127.0.0.1, throwaway keys) -- detach,
	# come back, two viewers
	if command -v ssh >/dev/null && [[ -x /usr/sbin/sshd ]] && command -v python3 >/dev/null; then
		${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/whisker-client" \
			"$HERE/client.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
			"${INC[@]}" $(pkg-config --cflags --libs sdl2)
		${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/whisker-code-web" \
			"$HERE/code.c" "$HERE/../web/host_web.c" "${INC[@]}"
		python3 "$HERE/../web/remote.py" "$OUT/whisker-code-web" "$OUT/whisker-client" "$OUT/whisker-code" || exit 1
		# §5am: the wire on one stream -- ssh -W, screens that say what they
		# draw, a program that dials a listening client through ssh -R
		python3 "$HERE/../web/duplex.py" "$OUT/whisker-code-web" "$OUT/whisker-client" "$OUT/whisker-code" || exit 1
		# the fourth independent read's host findings, each a check that
		# failed before its fix (clipboards, a dial, idle slots, long lines)
		python3 "$HERE/../web/review4.py" "$OUT/whisker-code-web" "$OUT/whisker-client" || exit 1
		python3 "$HERE/../web/keys.py" "$OUT/whisker-code-web" "$OUT/whisker-client" || exit 1   # §5as
		python3 "$HERE/../web/review5.py" "$OUT/whisker-code-web" "$OUT/whisker-client" || exit 1   # the fifth read
	else
		echo "      no ssh, sshd or python3: the remote check was skipped"
	fi
	# §5au: Windows and macOS. Windows: every window program cross-built,
	# one .exe each with SDL inside (the control: linked without -static it
	# needs SDL2.dll) and the manifest that makes file names UTF-8; run
	# under Wine when there is one. macOS: compiled for both kinds of Mac,
	# not linked (no SDK here), and Cmd made Ctrl only there.
	ROOT="$HERE/../.."
	if command -v x86_64-w64-mingw32-gcc >/dev/null && SDLW="$("$ROOT/tools/sdl-cross.sh" windows 2>/dev/null)"; then
		WOUT="$OUT/windows"; mkdir -p "$WOUT"
		WLIBS=(-L"$SDLW/lib" -lSDL2 -lm -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32
		       -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -ldinput8 -lpthread)
		WINC=(-I"$OUT/stub" -I"$OUT" -I"$HERE" -I"$ROOT/src" -I"$SDLW/include")
		x86_64-w64-mingw32-windres -I "$HERE/win" "$HERE/win/whisker.rc" -O coff -o "$WOUT/res.o"
		for P in demo input edit floor dock tabs form code; do
			x86_64-w64-mingw32-gcc -O2 -s -Wall -Wextra -Werror -static -mwindows -o "$WOUT/whisker-$P.exe" \
				"$HERE/$P.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" "$WOUT/res.o" "${WINC[@]}" "${WLIBS[@]}" \
				|| { echo "FAIL  $P.c does not build for Windows"; exit 1; }
		done
		echo "ok    every window program builds for Windows (MinGW-w64, SDL's own 2.30.9 release), under -Werror"
		# objdump's output held first: grep -q stopping early would SIGPIPE it,
		# and under pipefail a match would read as none (§5aq's lesson)
		IMP="$(x86_64-w64-mingw32-objdump -p "$WOUT/whisker-code.exe")"
		if grep -qi 'DLL Name: SDL2' <<<"$IMP"; then
			echo "FAIL  whisker-code.exe needs SDL2.dll beside it"; exit 1; fi
		x86_64-w64-mingw32-gcc -O2 -mwindows -o "$WOUT/dynamic.exe" "$HERE/demo.c" "$HERE/host_sdl.c" "$OUT/raster.c" \
			"${FONT[@]}" "${WINC[@]}" -L"$SDLW/lib" -lSDL2 -lpthread
		IMP="$(x86_64-w64-mingw32-objdump -p "$WOUT/dynamic.exe")"
		if grep -qi 'DLL Name: SDL2' <<<"$IMP"; then
			echo "ok    and each is one file: whisker-code.exe imports only Windows' own DLLs (the control: linked without -static, SDL2.dll)"
		else echo "FAIL  the control: a dynamic build should import SDL2.dll"; exit 1; fi
		if grep -aq 'activeCodePage.*UTF-8' "$WOUT/whisker-code.exe" && ! grep -aq activeCodePage "$WOUT/dynamic.exe"; then
			echo "ok    and carries the manifest: file names in UTF-8 (the control: one built without it does not)"
		else echo "FAIL  the UTF-8 manifest is not in whisker-code.exe"; exit 1; fi
		# step 2: the browser host and the client, on Winsock -- console
		# programs, since each says where it is on the terminal
		for P in demo input edit floor dock tabs form code; do
			x86_64-w64-mingw32-gcc -O2 -s -Wall -Wextra -Werror -static -mconsole -o "$WOUT/whisker-$P-web.exe" \
				"$HERE/$P.c" "$HERE/../web/host_web.c" "$WOUT/res.o" -I"$HERE" -I"$ROOT/src" -lws2_32 -lbcrypt \
				|| { echo "FAIL  $P.c does not build for Windows' browser host"; exit 1; }
		done
		x86_64-w64-mingw32-gcc -O2 -s -Wall -Wextra -Werror -static -mconsole -o "$WOUT/whisker-client.exe" \
			"$HERE/client.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" "$WOUT/res.o" "${WINC[@]}" "${WLIBS[@]}" \
			-lws2_32 -lbcrypt || { echo "FAIL  whisker-client does not build for Windows"; exit 1; }
		echo "ok    the browser host (every program) and whisker-client build for Windows, on Winsock, under -Werror"
		x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -Werror -static -mconsole -o "$WOUT/selftest.exe" "$HERE/selftest.c" \
			"$OUT/raster.c" "${FONT[@]}" "$WOUT/res.o" "${WINC[@]}" "${WLIBS[@]}"
		if command -v wine >/dev/null; then
			if SDL_VIDEODRIVER=dummy WINEDEBUG=-all wine "$WOUT/selftest.exe" >"$WOUT/selftest.out" 2>&1; then
				echo "ok    selftest.exe passes under Wine ($(grep -c '^ok' "$WOUT/selftest.out") checks)"
			else echo "FAIL  selftest.exe under Wine:"; grep FAIL "$WOUT/selftest.out" | head; exit 1; fi
			# a file named in UTF-8: the manifest makes Windows hand it over
			# as such (the control: built without it, the name arrives in
			# the old code page, caf\xe9, and is not the file's)
			x86_64-w64-mingw32-gcc -O2 -s -static -mwindows -o "$WOUT/nomanifest.exe" "$HERE/code.c" "$HERE/host_sdl.c" \
				"$OUT/raster.c" "${FONT[@]}" "${WINC[@]}" "${WLIBS[@]}"
			mkdir -p "$WOUT/files" && printf 'print "caf\xc3\xa9"\n' > "$WOUT/files/café.bas"
			W1="$(cd "$WOUT/files" && SDL_VIDEODRIVER=dummy WINEDEBUG=-all timeout 4 wine ../whisker-code.exe café.bas 2>&1 | tr -d '\r')" || true
			W0="$(cd "$WOUT/files" && SDL_VIDEODRIVER=dummy WINEDEBUG=-all timeout 4 wine ../nomanifest.exe café.bas 2>&1 | tr -d '\r')" || true
			if grep -q 'opened café.bas' <<<"$W1" && ! grep -q 'opened café.bas' <<<"$W0"; then
				echo "ok    whisker-code.exe opens café.bas under Wine (the control: without the manifest it cannot)"
			else echo "FAIL  café.bas on Windows: [$W1] / control [$W0]"; exit 1; fi
			# step 2 under Wine: the same suites the Linux programs pass, the
			# Windows programs in their place (their places file has no mode)
			for E in whisker-code-web whisker-form-web whisker-client; do
				printf '#!/bin/sh\nWINEDEBUG=-all exec wine "%s" "$@"\n' "$WOUT/$E.exe" > "$WOUT/$E"
				chmod +x "$WOUT/$E"
			done
			python3 "$HERE/../web/form.py" "$WOUT/whisker-form-web" > "$WOUT/form.out" 2>&1 \
				|| { echo "FAIL  form.py, Windows' browser host under Wine:"; grep FAIL "$WOUT/form.out"; exit 1; }
			for T in review4 keys review5; do
				WHISKER_WINE=1 python3 "$HERE/../web/$T.py" "$WOUT/whisker-code-web" "$WOUT/whisker-client" > "$WOUT/$T.out" 2>&1 \
					|| { echo "FAIL  $T.py, Windows' programs under Wine:"; grep FAIL "$WOUT/$T.out"; exit 1; }
			done
			echo "ok    under Wine, Windows' browser host and client pass form.py, review4.py, keys.py and review5.py ($(cat "$WOUT"/{form,review4,keys,review5}.out | grep -c '^ok') checks)"
		else
			echo "      no wine: the Windows programs were built, not run"
		fi
	else
		echo "      no MinGW-w64, or SDL's MinGW release could not be had: Windows not built"
	fi
	if command -v zig >/dev/null && MH="$("$ROOT/tools/sdl-cross.sh" mac 2>/dev/null)"; then
		for TG in aarch64-macos x86_64-macos; do
			for F in demo input edit floor dock tabs form code client host_sdl; do
				zig cc -target $TG -c -o "$OUT/mac-$F.o" -O2 -Wall -Wextra -Werror -DRV9_FONT_WIDE \
					-I"$OUT/stub" -I"$OUT" -I"$HERE" -I"$ROOT/src" -I"$MH" "$HERE/$F.c" \
					|| { echo "FAIL  $F.c does not compile for $TG"; exit 1; }
			done
			zig cc -target $TG -c -o "$OUT/mac-host_web.o" -O2 -Wall -Wextra -Werror -I"$HERE" -I"$ROOT/src" \
				"$HERE/../web/host_web.c" || { echo "FAIL  host_web.c does not compile for $TG"; exit 1; }
		done
		echo "ok    every window program, the client and the browser host compile for macOS, Apple silicon and Intel, under -Werror (not linked: no SDK here)"
		MACI="$(zig cc -target aarch64-macos -E -I"$OUT/stub" -I"$OUT" -I"$HERE" -I"$ROOT/src" -I"$MH" "$HERE/host_sdl.c" 2>/dev/null)"
		LINI="$(${CC:-gcc} -E -I"$OUT/stub" -I"$OUT" -I"$HERE" -I"$ROOT/src" $(pkg-config --cflags sdl2) "$HERE/host_sdl.c")"
		if grep -q 'KMOD_CTRL | KMOD_GUI' <<<"$MACI" && ! grep -q 'KMOD_CTRL | KMOD_GUI' <<<"$LINI"; then
			echo "ok    on macOS Cmd makes a chord as Ctrl does (the control: not on Linux)"
		else echo "FAIL  Cmd is not Ctrl on macOS, or is on Linux"; exit 1; fi
	else
		echo "      no zig, or SDL's headers could not be had: macOS not compiled"
	fi

	# §5at: the desktop's font beyond ASCII, at the pixels -- built as the
	# board builds RV-9's driver (whose wide checks must fail: the control)
	# and as this window does, and ASCII drawn byte for byte the same by both
	${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/fonttest-board" "$HERE/fonttest.c" \
		"$OUT/raster.c" "$OUT/font.c" -I"$OUT/stub" -I"$OUT"
	${CC:-gcc} -O2 -Wall -Wextra -Werror -o "$OUT/fonttest" "$HERE/fonttest.c" \
		"$OUT/raster.c" "${FONT[@]}" -I"$OUT/stub" -I"$OUT"
	if "$OUT/fonttest-board" "$OUT/font-board.ppm" >"$OUT/fonttest-board.out" 2>&1; then
		echo "FAIL  the board's build of RV-9's driver passed the wide font's checks: they test nothing"; exit 1
	fi
	n=$(grep -c '^FAIL' "$OUT/fonttest-board.out")
	echo "ok    the board's build of RV-9's driver: $n of the wide font's checks fail there (the control)"
	"$OUT/fonttest" "$OUT/font.ppm" | grep -v '^I ' || exit 1
	"$OUT/fonttest-board" "$OUT/ascii-board.ppm" ascii >/dev/null 2>&1
	"$OUT/fonttest" "$OUT/ascii.ppm" ascii >/dev/null 2>&1
	if cmp -s "$OUT/ascii-board.ppm" "$OUT/ascii.ppm" && [[ -s "$OUT/ascii.ppm" ]]; then
		echo "ok    every ASCII character and entity: the same pixels in both builds"
	else echo "FAIL  ASCII draws differently with the wide font"; exit 1; fi
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/selftest" \
		"$HERE/selftest.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec env SDL_VIDEODRIVER=dummy "$OUT/selftest"
fi

if [[ "${1:-}" == "--edit" ]]; then
	shift
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-edit" \
		"$HERE/edit.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-edit" "$@"
fi

if [[ "${1:-}" == "--floor" ]]; then
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-floor" \
		"$HERE/floor.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-floor"
fi

if [[ "${1:-}" == "--dock" ]]; then
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-dock" \
		"$HERE/dock.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-dock"
fi

if [[ "${1:-}" == "--tabs" ]]; then
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-tabs" \
		"$HERE/tabs.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-tabs"
fi

if [[ "${1:-}" == "--form" ]]; then
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-form" \
		"$HERE/form.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-form"
fi

if [[ "${1:-}" == "--client" ]]; then
	shift
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-client" \
		"$HERE/client.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-client" "$@"
fi

if [[ "${1:-}" == "--code" ]]; then
	shift
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-code" \
		"$HERE/code.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-code" "${1:-$HERE/sample.bas}"
fi

if [[ "${1:-}" == "--input" ]]; then
	shift
	${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-input" \
		"$HERE/input.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
		"${INC[@]}" $(pkg-config --cflags --libs sdl2)
	exec "$OUT/whisker-input" "$@"
fi

${CC:-gcc} -O2 -Wall -Wextra -o "$OUT/whisker-demo" \
	"$HERE/demo.c" "$HERE/host_sdl.c" "$OUT/raster.c" "${FONT[@]}" \
	"${INC[@]}" $(pkg-config --cflags --libs sdl2)
exec "$OUT/whisker-demo" "$@"
