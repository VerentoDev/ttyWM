#!/usr/bin/env bash
# Удаление ttyWM из системы.
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Запусти от root:  sudo ./uninstall.sh" >&2
    exit 1
fi

rm -f /usr/local/bin/ttyWM /usr/share/xsessions/ttywm.desktop
echo "ttyWM удалён из системы."
