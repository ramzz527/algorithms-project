#!/usr/bin/env bash
# REPORT.md -> REPORT.pdf (pandoc + headless Chrome)
set -euo pipefail
cd "$(dirname "$0")/.."
pandoc REPORT.md -s --embed-resources --css scripts/report.css -o /tmp/report.html --metadata lang=ko
google-chrome --headless --no-sandbox --disable-gpu --no-pdf-header-footer --print-to-pdf=REPORT.pdf /tmp/report.html 2>/dev/null
echo "REPORT.pdf written"
