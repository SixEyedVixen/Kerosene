#!/bin/sh
# Kerosene - the same tests under Wine (Linux). usage: run-wine.sh <folder with blocklist_test.exe, blocklist_plugin.dll and
# dummy.dll> [group], as tests\blocklist\run-tests.cmd leaves them in %TEMP%\kerosene-blocklist-test on Windows.
# Everything happens in the Wine prefix's temp folder ($WINEPREFIX, or ~/.wine).
set -e
here=$(cd "$(dirname "$0")" && pwd); from=$(cd "$1" && pwd); shift
export WINEDEBUG=-all LANG=${LANG:-C.UTF-8} LC_ALL=${LC_ALL:-C.UTF-8}
tmp=$(wine cmd /c 'echo %TEMP%' 2>/dev/null | tr -d '\r'); dir=$(winepath -u "$tmp" 2>/dev/null)/kerosene-blocklist-test
rm -rf "$dir"; mkdir -p "$dir"; cp "$from/blocklist_test.exe" "$from/blocklist_plugin.dll" "$from/dummy.dll" "$dir/"
if command -v python3 >/dev/null && command -v openssl >/dev/null; then
  python3 "$here/tls_server.py" "$dir" >/dev/null 2>&1 &
  for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do [ -f "$dir/port.txt" ] || sleep 0.5; done
  BLOCKLIST_TLS_PORT=$(cat "$dir/port.txt"); export BLOCKLIST_TLS_PORT
fi
cd "$dir"; rc=0
wine blocklist_test.exe "$@" 2>/dev/null | tee out.txt
grep -q FAILED out.txt && rc=1
touch stop
exit $rc
