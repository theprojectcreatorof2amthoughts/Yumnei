#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
LIMINE_VERSION="12.11.3"
LIMINE_DIR="${ROOT_DIR}/tools/limine"
ARCHIVE="${ROOT_DIR}/tools/limine-binary.tar.gz"
URL="https://github.com/limine-bootloader/limine/releases/download/v${LIMINE_VERSION}/limine-binary.tar.gz"

mkdir -p "${ROOT_DIR}/tools"
if [[ ! -f "${LIMINE_DIR}/limine-bios.sys" || ! -f "${LIMINE_DIR}/limine-bios-cd.bin" || ! -f "${LIMINE_DIR}/limine-uefi-cd.bin" ]]; then
    rm -rf "${LIMINE_DIR}"
    mkdir -p "${LIMINE_DIR}"
    if command -v curl >/dev/null 2>&1; then
        curl -fL "${URL}" -o "${ARCHIVE}"
    elif command -v wget >/dev/null 2>&1; then
        wget -O "${ARCHIVE}" "${URL}"
    else
        echo "error: curl or wget is required to download Limine" >&2
        exit 1
    fi
    tar -xzf "${ARCHIVE}" -C "${LIMINE_DIR}"
fi

if [[ ! -f "${LIMINE_DIR}/limine" ]]; then
    make -C "${LIMINE_DIR}"
fi

for file in limine limine-bios.sys limine-bios-cd.bin limine-uefi-cd.bin BOOTX64.EFI BOOTIA32.EFI; do
    if [[ ! -f "${LIMINE_DIR}/${file}" ]]; then
        echo "error: Limine binary release is missing ${file}" >&2
        echo "Inspect ${ARCHIVE} and update tools/fetch-limine.sh for its archive layout." >&2
        exit 1
    fi
done

echo "Limine ${LIMINE_VERSION} is ready in tools/limine."
