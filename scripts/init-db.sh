#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DATA="$ROOT/.pgdata"
PORT="${PGPORT:-55432}"
DB_NAME="${PGDATABASE:-kinovector}"
DB_USER="${PGUSER:-kinovector}"

if ! command -v initdb >/dev/null 2>&1; then
  echo "Не найдены утилиты PostgreSQL (initdb, pg_ctl)." >&2
  exit 1
fi

if [ ! -d "$DATA" ]; then
  echo "Инициализация кластера в $DATA"
  initdb -D "$DATA" -U "$DB_USER" --auth=trust >/dev/null
fi

if ! pg_ctl -D "$DATA" status >/dev/null 2>&1; then
  echo "Запуск PostgreSQL на порту $PORT"
  pg_ctl -D "$DATA" -o "-p $PORT -k $DATA" -l "$DATA/server.log" start >/dev/null
  sleep 1
fi

if ! psql -h "$DATA" -p "$PORT" -U "$DB_USER" -lqt | cut -d '|' -f 1 | grep -qw "$DB_NAME"; then
  createdb -h "$DATA" -p "$PORT" -U "$DB_USER" "$DB_NAME"
fi

psql -h "$DATA" -p "$PORT" -U "$DB_USER" -d "$DB_NAME" -v ON_ERROR_STOP=1 -f "$ROOT/db/schema.sql" >/dev/null

echo "PostgreSQL готов"
echo "DSN: host=$DATA port=$PORT dbname=$DB_NAME user=$DB_USER"
