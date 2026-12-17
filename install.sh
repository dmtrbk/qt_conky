#!/usr/bin/env bash
# Сборка qt_conky, пункты меню и автозапуск GNOME. Секреты не копирует.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
APP_DIR="$DATA_HOME/applications"
AUTOSTART_DIR="$CONFIG_HOME/autostart"
CFG_DIR="$CONFIG_HOME/qt_conky"
BIN="$ROOT/build/qt_conky"
START=1

usage() {
  cat <<'EOF'
Usage: ./install.sh [--no-start]

  Собирает ./build/qt_conky, ставит пункты меню и автозапуск
  с путём к этому каталогу. ~/.config/qt_conky/config.json не трогает.

  --no-start   только собрать и поставить файлы, виджет не перезапускать
EOF
}

for arg in "$@"; do
  case "$arg" in
    -h|--help) usage; exit 0 ;;
    --no-start) START=0 ;;
    *) echo "Неизвестный аргумент: $arg" >&2; usage >&2; exit 2 ;;
  esac
done

echo "==> сборка"
cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$ROOT/build" -j"$(nproc)"
[[ -x "$BIN" ]]

mkdir -p "$APP_DIR" "$AUTOSTART_DIR" "$CFG_DIR"
chmod 700 "$CFG_DIR"

echo "==> меню ($APP_DIR/qt_widjet.desktop)"
cat >"$APP_DIR/qt_widjet.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=qt_widjet
Comment=Прозрачный виджет рабочего стола
Exec=$BIN
Terminal=false
Categories=Utility;
StartupNotify=false
StartupWMClass=qt_widjet
EOF

echo "==> настройки ($APP_DIR/qt_conky-settings.desktop)"
cat >"$APP_DIR/qt_conky-settings.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Настройки qt_conky
Comment=Город, координаты и почта виджета
Exec=$BIN --settings
Terminal=false
Categories=Settings;
Keywords=погода;почта;координаты;город;
StartupNotify=false
EOF

echo "==> автозапуск ($AUTOSTART_DIR/qt_conky.desktop)"
cat >"$AUTOSTART_DIR/qt_conky.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=qt_widjet
Comment=Прозрачный виджет рабочего стола
Exec=$BIN
Terminal=false
Categories=Utility;
StartupNotify=false
StartupWMClass=qt_widjet
X-GNOME-Autostart-enabled=true
X-GNOME-Autostart-Delay=3
EOF

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "$APP_DIR" || true
fi

if [[ "$START" -eq 1 ]]; then
  if pgrep -x qt_conky >/dev/null 2>&1; then
    echo "==> перезапуск"
    kill $(pgrep -x qt_conky) || true
    sleep 0.4
  else
    echo "==> запуск"
  fi
  nohup env DISPLAY="${DISPLAY:-:0}" QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}" "$BIN" >/dev/null 2>&1 &
  disown || true
fi

echo
echo "Готово."
echo "  программа: $BIN"
echo "  конфиг:    $CFG_DIR/config.json"
echo "  настройки: ещё раз запустить программу или пункт «Настройки qt_conky»"
