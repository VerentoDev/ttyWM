#!/usr/bin/env bash
# Установка ttyWM в систему (нужны root-права).
set -euo pipefail

cd "$(dirname "$0")"

if [ "$(id -u)" -ne 0 ]; then
    echo "Запусти от root:  sudo ./install.sh" >&2
    exit 1
fi

if [ ! -x ./ttyWM ]; then
    echo "Сначала собери WM:  make" >&2
    exit 1
fi

install -Dm755 ttyWM        /usr/local/bin/ttyWM
install -Dm644 ttywm.desktop /usr/share/xsessions/ttywm.desktop

echo "ttyWM установлен."
echo "В SDDM выбери сессию 'ttyWM' в списке сессий на экране входа."
