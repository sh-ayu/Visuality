#!/usr/bin/env bash
# Publishes Visuality v1.0.0 after in-game verification.
# Usage: bash release/publish.sh   (from the Visuality folder)
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION=1.0.0
ZIP=release/Visuality-client-windows-x64.zip
REPO=sh-ayu/Visuality

TODAY=$(date +%Y-%m-%d)
sed -i "s/## \[$VERSION\] - Unreleased/## [$VERSION] - $TODAY/" CHANGELOG.md
python -I scripts/package.py
git add CHANGELOG.md
git -c user.name=sh-ayu -c user.email=174009190+sh-ayu@users.noreply.github.com \
  commit -q -m "chore: release v$VERSION" || true
git push -q origin main

gh repo edit "$REPO" --visibility public --accept-visibility-change-consequences
gh release create "v$VERSION" "$ZIP" --repo "$REPO" --target main \
  --title "Visuality $VERSION" --notes-file release/RELEASE_NOTES.md

curl -sSLf -o /dev/null -w "asset HTTP %{http_code}\n" \
  "https://github.com/$REPO/releases/download/v$VERSION/Visuality-client-windows-x64.zip"
echo "Done."
