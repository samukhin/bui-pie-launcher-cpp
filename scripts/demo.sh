#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)"
printf '%s\n' \
    'Monitor: eDP-1 BOE 0x095F 1920x1080' \
    'Monitor: DP-1 Dell Inc. DELL U2720Q 3840x2160' \
    'Window: Firefox — GitHub (0x55a3c0)' \
    'Window: OBS Studio 31.0 (0x31d2ef)' \
    'Window: Alacritty — build log (0x1a2b3c)' \
    'Window: Blender — scene.blend (0x4d5e6f)' \
    'Window: Chromium — Documentation (0x708192)' \
    'Window: Files — Home (0xa3b4c5)' \
    'Window: GIMP — artwork.xcf (0xd6e7f8)' \
    'Window: LibreOffice Writer — notes.odt (0x102938)' \
    'Window: mpv — lecture.mp4 (0x475869)' \
    'Window: Signal — Chat (0x7a8b9c)' \
    'Window: Terminal — tests (0xadbccd)' \
    'Window: Thunderbird — Inbox (0xe0f1a2)' \
    'Window: VS Code — chooser.cpp (0x13b4d5)' \
    'Window: VLC — presentation.mkv (0x46c7e8)' \
    'Monitor: HDMI-A-1 Samsung 0x0F21 2560x1440' \
    'Monitor: HDMI-A-2 LG Electronics 0x1C3D 1920x1200' \
    'Window: Calculator (0x2e4f60)' \
    'Window: Image Viewer — screenshot.png (0x5f7081)' \
    'Window: Music — playlist (0x8192a3)' \
    'Window: Settings — Display (0xb3c4d5)' \
    'Window: Steam — Library (0xd5e6f7)' \
    'Window: Telegram — Updates (0x071829)' |
    "${ROOT}/bin/bui-pie-launcher" --chooser "$@"
