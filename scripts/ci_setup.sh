#!/usr/bin/env bash
# scripts/ci_setup.sh — Prepare the CI container (ghcr.io/cybrid-systems/aura) for `aura test`.
#
# The aura image ships neither a C compiler nor the full-system boot images, while the
# std/csub tests compile generated C into .so files and the FS tests boot real Debian kernels.
#   1. Install a native C compiler (cc) with apt when it is missing.
#   2. Download the pinned Debian 13 kernel / OpenSBI firmware into images/ (gitignored)
#      and verify their sha256. Small DTB + initramfs fixtures are committed in tests/fixtures.
# Idempotent: existing files with the right sha256 are kept.
set -euo pipefail
cd "$(dirname "$0")/.."

if ! command -v cc >/dev/null 2>&1; then
  echo "[ci_setup] cc not found: installing gcc binutils libc6-dev"
  SUDO=""
  if [ "$(id -u)" != 0 ] && command -v sudo >/dev/null 2>&1; then SUDO="sudo"; fi
  $SUDO apt-get update -qq
  # --reinstall: the image's dpkg database lists binutils/libc6-dev but their files are absent.
  $SUDO apt-get install -y -qq --no-install-recommends --reinstall gcc libc6-dev binutils >/dev/null
fi
cc --version | head -1
command -v ld >/dev/null 2>&1 || { echo "[ci_setup] ld (binutils) missing" >&2; exit 1; }

DEB=http://deb.debian.org/debian/pool/main
fetch() { # url dest
  perl -MIO::Socket::INET -e '
    my ($url, $dest) = @ARGV;
    for (my $redir = 0; $redir < 5; $redir++) {
      my ($host, $path) = $url =~ m{^http://([^/]+)(/.*)$} or die "bad url $url\n";
      my $s = IO::Socket::INET->new(PeerAddr => $host, PeerPort => 80, Proto => "tcp", Timeout => 60)
        or die "connect $host: $!\n";
      print $s "GET $path HTTP/1.0\r\nHost: $host\r\n\r\n";
      my $d = ""; while (read($s, my $b, 1 << 16)) { $d .= $b }
      close $s;
      my ($h, $body) = split(/\r\n\r\n/, $d, 2);
      my ($code) = $h =~ m{^HTTP/\S+\s+(\d+)};
      if ($code && $code =~ /^3/ && $h =~ /^Location:\s*(\S+)/mi) { $url = $1; $url =~ s/^https:/http:/; next; }
      die "GET $url -> " . ($code // "?") . "\n" unless $code && $code == 200;
      open(my $o, ">", $dest) or die "write $dest: $!\n"; binmode $o; print $o $body; close $o;
      exit 0;
    }
    die "too many redirects\n";
  ' "$1" "$2"
}

sha_ok() { [ -f "$1" ] && [ "$(sha256sum "$1" | cut -d" " -f1)" = "$2" ]; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# dest sha256 deb-url member
stage() {
  local dest="$1" sha="$2" url="$3" member="$4"
  if sha_ok "$dest" "$sha"; then echo "[ci_setup] cached $dest"; return; fi
  local deb="$TMP/$(basename "$url")"
  [ -f "$deb" ] || fetch "$url" "$deb"
  local x="$TMP/x-$(basename "$dest")-$RANDOM"
  mkdir -p "$x" "$(dirname "$dest")"
  dpkg-deb -x "$deb" "$x"
  cp "$x/$member" "$dest"
  sha_ok "$dest" "$sha" || { echo "[ci_setup] sha256 mismatch for $dest" >&2; exit 1; }
  echo "[ci_setup] staged $dest"
}

stage images/arm64/Image 9c37ace54ef7e1919411fd912e9f34d6982ddd7f4c8ef3c8aee56f4c4d70db67 \
  "$DEB/l/linux-signed-arm64/linux-image-6.12.107+deb13-arm64_6.12.107-1_arm64.deb" \
  boot/vmlinuz-6.12.107+deb13-arm64
stage images/rv64/Image 8898c27a38f0bfcc3d9a4b0687ee752c4a2b3028576f919ba8955d2cbd6d4722 \
  "$DEB/l/linux/linux-image-6.12.107+deb13-riscv64_6.12.107-1_riscv64.deb" \
  boot/vmlinux-6.12.107+deb13-riscv64
stage images/rv64/fw_jump.bin fef40f6ab4ba237328178f02afbb30e4053b548b637f25384ff399ed3e5551e0 \
  "$DEB/o/opensbi/opensbi_1.6-1_all.deb" \
  usr/lib/riscv64-linux-gnu/opensbi/generic/fw_jump.bin
