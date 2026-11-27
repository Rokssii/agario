#!/usr/bin/env bash
set -euo pipefail

SCRIPT_PATH="$(readlink -f "${BASH_SOURCE[0]}")"
ROOT_DIR="$(cd "$(dirname "${SCRIPT_PATH}")" && pwd)"

# -------- CMake --------
# Если cmake не в PATH — укажите полный путь.
# Приоритет: переменная окружения CMAKE_BIN -> cmake из PATH
CMAKE_BIN="${CMAKE_BIN:-cmake}"

if ! command -v "${CMAKE_BIN}" >/dev/null 2>&1; then
    echo "ОШИБКА: cmake не найден (CMAKE_BIN=${CMAKE_BIN})"
    echo "Укажите путь: CMAKE_BIN=/opt/cmake-4.4.5/bin/cmake $0 ..."
    exit 1
fi

echo ">>> Используется CMake: $("${CMAKE_BIN}" --version | head -n1)"

BUILD_TYPE="${BUILD_TYPE:-Release}"
TARGET="${1:-all}"
JOBS="${JOBS:-$( (nproc 2>/dev/null || getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2) )}"

BUILD_DIR="${ROOT_DIR}/build/${TARGET}"

check_mysql() {
    if ! dpkg -s libmysqlcppconn-dev >/dev/null 2>&1; then
        echo "ОШИБКА: не установлен libmysqlcppconn-dev."
        echo "Установите: sudo apt install libmysqlcppconn-dev"
        exit 1
    fi
}

configure_and_build() {
    local server_flag="$1"
    local client_flag="$2"

    echo ">>> Конфигурация: BUILD_SERVER=${server_flag} BUILD_CLIENT=${client_flag} TYPE=${BUILD_TYPE}"
    "${CMAKE_BIN}" -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
          -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
          -DBUILD_SERVER="${server_flag}" \
          -DBUILD_CLIENT="${client_flag}"

    echo ">>> Сборка (jobs=${JOBS})"
    "${CMAKE_BIN}" --build "${BUILD_DIR}" --parallel "${JOBS}" --config "${BUILD_TYPE}"
}

case "${TARGET}" in
    all)    configure_and_build ON ON ;;
    server) check_mysql; configure_and_build ON OFF ;;
    client) configure_and_build OFF ON ;;
    clean)
        echo ">>> Удаление ${ROOT_DIR}/build"
        rm -rf "${ROOT_DIR}/build"
        echo ">>> Готово (build очищен)."
        exit 0
        ;;
    *)
        echo "Использование: $0 [all|server|client|clean]"
        echo "Переменные окружения: CMAKE_BIN=..., BUILD_TYPE=Debug|Release, JOBS=N"
        exit 1
        ;;
esac

echo ">>> Готово. Бинарники:"
echo "    ${BUILD_DIR}/bin/"