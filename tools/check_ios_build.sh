#!/bin/bash
# check_ios_build.sh BUILD_DIR: build aether_ios_check, Aether's own sources compiled as the
# iOS app compiles them, and on macOS list a writable static the front end keeps.
#
# The app's build force-includes pscal-core's vproc shim, which brings in <unistd.h> and
# <fcntl.h>: an enumerator named like one of their macros (`R_OK`, `X_OK`, `F_TEST`) does
# not compile there. And every front end runs as a thread of one process, so a static the
# front end writes is shared by every tab: it has to be PSCAL_THREAD_LOCAL, or `static
# const` when nothing writes it. The umbrella's Tests/ios_host_statics.sh finds the same
# after a full iOS-flavoured build; this finds it in Aether's own ctest.
set -euo pipefail
B="${1:?usage: check_ios_build.sh <build dir>}"
LOG="$B/aether_ios_check.log"
if ! cmake --build "$B" --target aether_ios_check -j 4 > "$LOG" 2>&1; then
    grep -E "error:" "$LOG" | head -40 || true
    echo "FAIL aether_ios_check: the front end does not compile with <unistd.h> and <fcntl.h> included first, as in the iOS app; give enumerators a prefix no libc macro has (see $LOG)"
    exit 1
fi
if [ "$(uname)" != "Darwin" ]; then
    echo "PASS aether_ios_check: it compiles (the list of writable statics needs macOS nm -m)"
    exit 0
fi
# Process-wide on purpose: the builtin signature table, filled once under pthread_once.
ALLOWED=" _g_sigArity _g_sigArityCount _g_sigArityCap _g_sigArityOnce "
status=0
while read -r object; do
    while read -r symbol; do
        [ -n "$symbol" ] || continue
        case "$ALLOWED" in *" $symbol "*) continue ;; esac
        echo "FAIL aether_ios_check: $symbol in $(basename "$object") is process-wide in the iOS app; make it PSCAL_THREAD_LOCAL, or static const when nothing writes it"
        status=1
    done < <(nm -m "$object" 2>/dev/null | awk '/\(__DATA,__data\)|\(__DATA,__bss\)|\(__DATA,__common\)|\(common\)/ { if ($NF !~ /^ltmp/) print $NF }')
done < <(find "$B/CMakeFiles/aether_ios_check.dir" -name '*.o' | sort)
[ "$status" -eq 0 ] && echo "PASS aether_ios_check"
exit "$status"
