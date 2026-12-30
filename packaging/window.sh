#!/usr/bin/env bash
# Puts the companion's window (companion/ui) into Electron; run by GoReleaser.
#
#   packaging/window.sh VERSION
#
# Writes to build/ (gitignored):
#   doormutex-companion-ui_VERSION_linux_{amd64,arm64}.{deb,rpm,pkg.tar.zst,AppImage}
#   window/   what is packed into them
#
# A package of its own: Electron is large, and the companion works without it.
# GoReleaser can't build it, as it has no Go binary (packaging/window/nfpm.yaml).
#
# The downloads are pinned in packaging/window/downloads.sha256 and kept in
# ~/.cache/doormutex. mksquashfs comes from the system, or else from Docker.
set -euo pipefail
cd "$(dirname "$0")/.."

version=${1:?usage: window.sh VERSION}
version=${version#v}
cache=${XDG_CACHE_HOME:-$HOME/.cache}/doormutex
nfpm=github.com/goreleaser/nfpm/v2/cmd/nfpm@v2.49.2
pins=packaging/window/downloads.sha256
mkdir -p "$cache"

# fetch PATTERN: prints the path of the one download that matches.
fetch() {
  local sum url file
  read -r sum url < <(grep -- "$1\$" "$pins")
  file=$cache/$sum-${url##*/}
  if [[ ! -f $file ]]; then
    curl -fsSL --retry 3 -o "$file.part" "$url"
    echo "$sum  $file.part" | sha256sum --check --quiet >&2
    mv "$file.part" "$file"
  fi
  echo "$file"
}

squash() {
  local args=(-noappend -no-progress -quiet -root-owned -comp zstd -Xcompression-level 19)
  if command -v mksquashfs >/dev/null; then
    mksquashfs "$1" "$2" "${args[@]}"
  else
    docker run --rm -v "$PWD/build:/build" alpine:3.22 sh -c \
      'apk add -q squashfs-tools && mksquashfs "$@" && chown '"$(id -u):$(id -g)"' "/$2"' sh "$1" "$2" "${args[@]}"
  fi
}

build() {
  local arch=$1 electron runtime out app zip dir image name pids=() p
  case $arch in
    amd64) electron=linux-x64.zip runtime=runtime-x86_64 ;;
    arm64) electron=linux-arm64.zip runtime=runtime-aarch64 ;;
  esac
  out=build/window/$arch
  app=$out/app
  mkdir -p "$app"
  zip=$(fetch "$electron")
  python3 -I -m zipfile -e "$zip" "$app"
  mv "$app/electron" "$app/doormutex-companion-ui"
  mv "$app/LICENSE" "$app/LICENSE.electron.txt"
  mv "$app/chrome-sandbox" "$out/"
  rm -f "$app/resources/default_app.asar"
  mkdir "$app/resources/app"
  cp -R companion/ui/{backend.js,languages.js,main.js,preload.js,package.json,icon.png,locales,renderer} "$app/resources/app/"
  sed -i "s/\"version\": \"0.0.0\"/\"version\": \"$version\"/" "$app/resources/app/package.json"
  grep -q "\"version\": \"$version\"" "$app/resources/app/package.json"
  chmod -R u=rwX,go=rX "$out"
  chmod 755 "$app"/{doormutex-companion-ui,chrome_crashpad_handler}

  dir=$out/AppDir
  mkdir -p "$dir/usr/lib"
  cp -R "$app" "$dir/usr/lib/doormutex-companion-ui"
  install -m755 packaging/window/AppRun "$dir/AppRun"
  cp packaging/window/doormutex-companion-ui.desktop LICENSE "$dir/"
  cp companion/ui/icon.png "$dir/doormutex-companion-ui.png"
  ln -s doormutex-companion-ui.png "$dir/.DirIcon"
  name=build/doormutex-companion-ui_${version}_linux_$arch
  image=$name.AppImage
  sed -e "s/@ARCH@/$arch/g" -e "s/@VERSION@/$version/g" packaging/window/nfpm.yaml > "$out/nfpm.yaml"
  "$tools/nfpm" package -f "$out/nfpm.yaml" -p deb -t "$name.deb" & pids+=($!)
  "$tools/nfpm" package -f "$out/nfpm.yaml" -p rpm -t "$name.rpm" & pids+=($!)
  "$tools/nfpm" package -f "$out/nfpm.yaml" -p archlinux -t "$name.pkg.tar.zst" & pids+=($!)
  squash "$dir" "$out/image.squashfs"
  cat "$(fetch "$runtime")" "$out/image.squashfs" > "$image"
  chmod 755 "$image"
  for p in "${pids[@]}"; do wait "$p"; done
  rm -r "$dir" "$out/image.squashfs"
}

rm -rf build/window
mkdir -p build/window
tools=$PWD/build/window/bin
GOBIN=$tools go install "$nfpm"
build amd64 & amd64=$!
build arm64 & arm64=$!
wait "$amd64"
wait "$arm64"
