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
  plantuml -tpng -Sdpi=200 "$file"
done

echo "Готово: PNG обновлены в $ROOT/docs/uml"
