#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/docs/uml"

if ! command -v plantuml >/dev/null 2>&1; then
  echo "PlantUML не найден. Установите plantuml и Java 17+." >&2
  exit 1
fi

for file in *.puml; do
  echo "Сборка $file"
  # Явно включаем headless-режим: сборка документации не должна зависеть
  # от наличия графической сессии/X11 на CI или сервере.
  JAVA_TOOL_OPTIONS="${JAVA_TOOL_OPTIONS:-} -Djava.awt.headless=true" \
    plantuml -tpng -Sdpi=200 "$file"
done

echo "Готово: PNG обновлены в $ROOT/docs/uml"
