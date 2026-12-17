#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat >&2 <<'EOF'
Usage: tools/deploy-web-assets.sh WEB_ARCHIVE.tar.gz user@host:/remote/site/path

Deploys the release-owned web payload:
  install.html  installer page
  downloads/    firmware package
  web/          installer and vendor JavaScript
  SHA256SUMS    package checksum

Other website files, such as a separate manual page, are left untouched.
EOF
}

if [[ $# -ne 2 ]]; then
    usage
    exit 2
fi

archive=$1
destination=$2

if [[ ! -s "$archive" ]]; then
    echo "archive not found or empty: $archive" >&2
    exit 1
fi

work_dir="$(mktemp -d "${TMPDIR:-/tmp}/fm1-web-deploy.XXXXXX")"
cleanup() {
    rm -rf "$work_dir"
}
trap cleanup EXIT

tar -xzf "$archive" -C "$work_dir"
test -s "$work_dir/install.html"
test -s "$work_dir/SHA256SUMS"

package_path="$(find "$work_dir/downloads" -maxdepth 1 -type f -name '*.fwsc' -print -quit)"
installer_path="$(find "$work_dir/web" -maxdepth 1 -type f -name '*-installer.js' -print -quit)"
test -n "$package_path"
test -s "$package_path"
test -n "$installer_path"
test -s "$installer_path"

if command -v sha256sum >/dev/null 2>&1; then
    (cd "$work_dir" && sha256sum -c SHA256SUMS)
else
    (cd "$work_dir" && shasum -a 256 -c SHA256SUMS)
fi

echo "Verified $(basename "$package_path")"
echo "Deploying install.html, downloads/, web/, and SHA256SUMS to $destination"
scp -r "$work_dir/install.html" "$work_dir/downloads" "$work_dir/web" \
    "$work_dir/SHA256SUMS" "$destination/"
echo "Deployment complete; other website files were not modified."
