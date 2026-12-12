#!/usr/bin/env bash
# =====================================================================
#  fetch_test_deps.sh - download headers needed by the host tests
# =====================================================================
#  The host tests (test/host) link against the real ArduinoJson headers
#  so that JSON parsing behaviour matches the firmware exactly. Those
#  headers are NOT vendored into the repository; they are fetched here.
#
#  Usage:
#    ./tools/fetch_test_deps.sh
#
#  Requirements: git + network access to github.com.
#  If your platform packages ArduinoJson (or PlatformIO is installed),
#  you can also point ARDUINOJSON_SRC at an existing source tree:
#    ARDUINOJSON_SRC=/path/to/ArduinoJson/src ./tools/fetch_test_deps.sh
# =====================================================================
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "${HERE}/.." && pwd)"
DEST="${ROOT}/test/host/vendor/ArduinoJson/src"
VERSION="v7.4.2"
TARBALL="https://github.com/bblanchon/ArduinoJson/archive/refs/tags/${VERSION}.tar.gz"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT

if [ -n "${ARDUINOJSON_SRC:-}" ]; then
  if [ ! -f "${ARDUINOJSON_SRC}/ArduinoJson.h" ]; then
    echo "error: ARDUINOJSON_SRC does not look like ArduinoJson/src" >&2
    exit 1
  fi
  echo "== Using ArduinoJson from ${ARDUINOJSON_SRC}"
  rm -rf "${DEST}"
  mkdir -p "${DEST}"
  cp -R "${ARDUINOJSON_SRC}/." "${DEST}/"
  echo "== Installed to ${DEST#${ROOT}/}"
  exit 0
fi

echo "== Fetching ArduinoJson ${VERSION}"
if command -v curl >/dev/null 2>&1; then
  curl -fsSL "${TARBALL}" -o "${TMP}/aj.tar.gz"
else
  wget -q "${TARBALL}" -O "${TMP}/aj.tar.gz"
fi

mkdir -p "${TMP}/src"
tar -xzf "${TMP}/aj.tar.gz" -C "${TMP}"
SRCDIR="${TMP}/ArduinoJson-${VERSION#v}/src"
if [ ! -f "${SRCDIR}/ArduinoJson.h" ]; then
  echo "error: unexpected archive layout" >&2
  exit 1
fi

rm -rf "${DEST}"
mkdir -p "${DEST}"
cp -R "${SRCDIR}/." "${DEST}/"
printf '%s\n' "${VERSION}" > "${ROOT}/test/host/vendor/ArduinoJson/VERSION"

echo "== Installed ArduinoJson ${VERSION} to ${DEST#${ROOT}/}"
echo "   (test/host/vendor is git-ignored; re-run this after a clean clone)"
