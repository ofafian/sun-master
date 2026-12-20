#!/usr/bin/env bash
# Build the marketing site: stamps site/ into dist-site/ and zips it as sunmaster-site.zip
# (drag the zip or the folder onto Netlify). Usage: scripts/build-site.sh [version] [repo]
set -euo pipefail
cd "$(dirname "$0")/.."
tag="${1:-$(git describe --tags --abbrev=0 --match 'v*' 2>/dev/null || true)}"
repo="${2:-${GITHUB_REPOSITORY:-ofafian/sun-master}}"
rm -rf dist-site sunmaster-site.zip
cp -r site dist-site
if [ -n "$tag" ]; then
  version="${tag#v}"
else
  version="0.1.0"; tag=""
fi
sed -i -e "s|{{VERSION}}|$version|g" -e "s|{{TAG}}|${tag:-latest}|g" -e "s|{{REPO}}|$repo|g" dist-site/index.html
if [ -z "$tag" ]; then
  # no release yet: point downloads at the releases page
  sed -i -e "s|/releases/download/latest/[^\"']*|/releases|g" -e "s|/releases/tag/latest|/releases|g" dist-site/index.html
fi
if grep -q '{{' dist-site/index.html; then echo "unreplaced placeholder" >&2; exit 1; fi
(cd dist-site && zip -qr ../sunmaster-site.zip .)
echo "Built dist-site/ and sunmaster-site.zip (version $version, repo $repo)"
