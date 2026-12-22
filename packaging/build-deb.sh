#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${1:-${PROJECT_ROOT}/build-easyprint-unknown-Release}"
APP_NAME="easyprint"
APP_DIR_NAME="easyprint"
VERSION="${VERSION:-1.0.0}"
ARCH="${ARCH:-amd64}"
PKG_NAME="${PKG_NAME:-easyprint}"
INSTALL_ROOT="/opt/${APP_DIR_NAME}"
STAGE_DIR="${PROJECT_ROOT}/dist/${PKG_NAME}_${VERSION}_${ARCH}"
DEB_PATH="${PROJECT_ROOT}/dist/${PKG_NAME}_${VERSION}_${ARCH}.deb"

require_file() {
  local path="$1"
  if [[ ! -e "${path}" ]]; then
    echo "Missing required file: ${path}" >&2
    exit 1
  fi
}

require_cmd() {
  local cmd="$1"
  if ! command -v "${cmd}" >/dev/null 2>&1; then
    echo "Missing required command: ${cmd}" >&2
    exit 1
  fi
}

require_cmd dpkg-deb
require_cmd fakeroot
require_file "${BUILD_DIR}/${APP_NAME}"
require_file "${BUILD_DIR}/qt.conf"
require_file "${SCRIPT_DIR}/easyprint.desktop"
require_file "${SCRIPT_DIR}/icon.svg"

rm -rf "${STAGE_DIR}"
mkdir -p \
  "${STAGE_DIR}/DEBIAN" \
  "${STAGE_DIR}${INSTALL_ROOT}" \
  "${STAGE_DIR}/usr/share/applications" \
  "${STAGE_DIR}/usr/share/icons/hicolor/scalable/apps" \
  "${STAGE_DIR}/etc/udev/rules.d"

# 保持与 linuxdeployqt 输出一致的目录结构：可执行文件、qt.conf 与 lib/plugins 同级
cp -a "${BUILD_DIR}/${APP_NAME}" "${STAGE_DIR}${INSTALL_ROOT}/"
cp -a "${BUILD_DIR}/qt.conf" "${STAGE_DIR}${INSTALL_ROOT}/"

for dir in lib plugins translations doc; do
  if [[ -d "${BUILD_DIR}/${dir}" ]]; then
    cp -a "${BUILD_DIR}/${dir}" "${STAGE_DIR}${INSTALL_ROOT}/"
  fi
done

# 如果有 AppRun 符号链接也一并复制
if [[ -L "${BUILD_DIR}/AppRun" ]]; then
  cp -a "${BUILD_DIR}/AppRun" "${STAGE_DIR}${INSTALL_ROOT}/"
fi

install -m 0644 "${SCRIPT_DIR}/easyprint.desktop" "${STAGE_DIR}/usr/share/applications/${PKG_NAME}.desktop"
install -m 0644 "${SCRIPT_DIR}/icon.svg" "${STAGE_DIR}/usr/share/icons/hicolor/scalable/apps/${PKG_NAME}.svg"

# udev 规则：允许普通用户访问 USB 打印机设备节点
install -m 0644 "${SCRIPT_DIR}/99-easyprint-printers.rules" "${STAGE_DIR}/etc/udev/rules.d/99-easyprint-printers.rules"

INSTALLED_SIZE="$(du -sk "${STAGE_DIR}" | awk '{print $1}')"

cat > "${STAGE_DIR}/DEBIAN/control" <<EOF
Package: ${PKG_NAME}
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: ${ARCH}
Maintainer: liuhao <liuhao@example.com>
Depends: libc6 (>= 2.29), libstdc++6 (>= 9), libgcc-s1, libgl1, libx11-6, libx11-xcb1, libxcb1, libxext6, libxrender1, libxi6, libsm6, libice6, libfontconfig1, libfreetype6, libxkbcommon0, libxkbcommon-x11-0
Installed-Size: ${INSTALLED_SIZE}
Description: EasyPrint printer manager
 EasyPrint (易印) - printer management tool packaged for Kylin Linux.
EOF

cat > "${STAGE_DIR}/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
DESKTOP_SRC="/usr/share/applications/easyprint.desktop"

# 更新桌面数据库和图标缓存
if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database /usr/share/applications || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -q /usr/share/icons/hicolor || true
fi

# 为所有用户创建桌面快捷方式（兼容中文"桌面"和英文"Desktop"）
for home_dir in /home/* /root; do
  [ -d "$home_dir" ] || continue
  for desktop_dir in "$home_dir/Desktop" "$home_dir/桌面"; do
    if [ -d "$desktop_dir" ]; then
      cp -f "$DESKTOP_SRC" "$desktop_dir/easyprint.desktop"
      chmod 0755 "$desktop_dir/easyprint.desktop"
      # 修正属主，使快捷方式归属于对应用户
      owner=$(stat -c '%U:%G' "$home_dir" 2>/dev/null || true)
      [ -n "$owner" ] && chown "$owner" "$desktop_dir/easyprint.desktop" 2>/dev/null || true
    fi
  done
done

# 重载 udev 规则，使 USB 打印机权限立即生效（无需重新插拔）
if command -v udevadm >/dev/null 2>&1; then
  udevadm control --reload-rules 2>/dev/null || true
  udevadm trigger --subsystem-match=usb --action=change 2>/dev/null || true
fi

exit 0
EOF

cat > "${STAGE_DIR}/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e

# 卸载时清除所有用户的桌面快捷方式
for home_dir in /home/* /root; do
  [ -d "$home_dir" ] || continue
  for desktop_dir in "$home_dir/Desktop" "$home_dir/桌面"; do
    rm -f "$desktop_dir/easyprint.desktop" 2>/dev/null || true
  done
done

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database /usr/share/applications || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
  gtk-update-icon-cache -q /usr/share/icons/hicolor || true
fi

exit 0
EOF

chmod 0755 "${STAGE_DIR}/DEBIAN/postinst" "${STAGE_DIR}/DEBIAN/postrm"

mkdir -p "${PROJECT_ROOT}/dist"
rm -f "${DEB_PATH}"
fakeroot dpkg-deb --build "${STAGE_DIR}" "${DEB_PATH}"

echo "Created package: ${DEB_PATH}"

# 将 deb 包复制到共享文件夹（优先根目录，不可写时降级到 deb/ 子目录）
SHARE_CANDIDATES=(
  "/mnt/hgfs"123
  "/mnt/hgfs/deb"
  "/mnt/hgfs/Downloads"
)
COPIED=false
for d in "${SHARE_CANDIDATES[@]}"; do
  if [[ -d "${d}" ]] && [[ -w "${d}" ]]; then
    cp -f "${DEB_PATH}" "${d}/"
    echo "Copied to shared folder: ${d}/$(basename "${DEB_PATH}")"
    COPIED=true
    break
  fi
done
if [[ "${COPIED}" != "true" ]]; then
  echo "Warning: shared folder /mnt/hgfs not writable, skipped copying." >&2
fi
