#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
command -v python3 >/dev/null || { echo "Install Python 3 first using your distribution's package manager." >&2; exit 1; }
exec python3 "$root/scripts/source-install.py" install "$@"
