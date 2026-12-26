#!/usr/bin/env bash
set -euo pipefail

if [[ "${EUID}" -ne 0 ]]; then
  echo "Запустите скрипт от root: sudo bash setup.sh"
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SNI="${SNI:-www.microsoft.com}"
REMARK="${REMARK:-AvnTG-NL}"

if ! command -v docker >/dev/null 2>&1; then
  echo "[1/5] Установка Docker..."
  apt-get update -y
  apt-get install -y ca-certificates curl ufw
  curl -fsSL https://get.docker.com | sh
fi

if ! docker compose version >/dev/null 2>&1; then
  apt-get update -y
  apt-get install -y docker-compose-plugin
fi

echo "[2/5] Генерация ключей VLESS + XTLS-Reality..."
docker pull ghcr.io/sagernet/sing-box:latest >/dev/null

UUID="$(docker run --rm ghcr.io/sagernet/sing-box:latest generate uuid)"
KEYPAIR="$(docker run --rm ghcr.io/sagernet/sing-box:latest generate reality-keypair)"
PRIVATE_KEY="$(echo "${KEYPAIR}" | awk '/PrivateKey:/ {print $2}')"
PUBLIC_KEY="$(echo "${KEYPAIR}" | awk '/PublicKey:/ {print $2}')"
SHORT_ID="$(docker run --rm ghcr.io/sagernet/sing-box:latest generate rand --hex 8)"

if [[ -z "${UUID}" || -z "${PRIVATE_KEY}" || -z "${PUBLIC_KEY}" || -z "${SHORT_ID}" ]]; then
  echo "Ошибка генерации ключей sing-box."
  exit 1
fi

echo "[3/5] Формирование config.json (логи отключены, приватные сети заблокированы)..."
sed \
  -e "s|__UUID__|${UUID}|g" \
  -e "s|__PRIVATE_KEY__|${PRIVATE_KEY}|g" \
  -e "s|__SHORT_ID__|${SHORT_ID}|g" \
  -e "s|__SNI__|${SNI}|g" \
  "${SCRIPT_DIR}/config.template.json" > "${SCRIPT_DIR}/config.json"
chmod 600 "${SCRIPT_DIR}/config.json"

echo "[4/5] Настройка UFW (разрешены только SSH 22/tcp и 443/tcp)..."
ufw allow 22/tcp >/dev/null
ufw allow 443/tcp >/dev/null
ufw --force enable >/dev/null

echo "[5/5] Запуск контейнера avntg-vps-nl..."
cd "${SCRIPT_DIR}"
docker compose up -d

SERVER_IP="$(curl -4fsS https://api.ipify.org || hostname -I | awk '{print $1}')"
VLESS_URI="vless://${UUID}@${SERVER_IP}:443?encryption=none&security=reality&sni=${SNI}&pbk=${PUBLIC_KEY}&sid=${SHORT_ID}&fp=chrome&flow=xtls-rprx-vision#${REMARK}"

echo ""
echo "================================================================"
echo "VPS (VLESS + XTLS-Reality) запущен без логирования трафика."
echo "Вставьте строку ниже в AvnTG -> Сеть и VPS -> Быстрый импорт:"
echo ""
echo "${VLESS_URI}"
echo "================================================================"
