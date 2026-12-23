#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
set -euo pipefail

# The Ubuntu 24.04 runners also carry unrelated vendor repositories. Use
# the runner's signed Ubuntu sources for both steps without editing the image.
apt_options=(
    -o Dir::Etc::sourcelist=/etc/apt/sources.list.d/ubuntu.sources
    -o Dir::Etc::sourceparts=-
    -o Acquire::Retries=2
)
sudo apt-get "${apt_options[@]}" -o APT::Update::Error-Mode=any update
# Match jurplel/install-qt-action b344308e, including Qt >= 6.5 cursor support.
packages=(
    build-essential libgl1-mesa-dev libgstreamer-gl1.0-0 libpulse-dev libxcb-glx0
    libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 libxcb-render-util0
    libxcb-render0 libxcb-shape0 libxcb-shm0 libxcb-sync1 libxcb-util1 libxcb-xfixes0
    libxcb-xinerama0 libxcb1 libxkbcommon-dev libxkbcommon-x11-0 libxcb-xkb-dev
    libxcb-cursor0
)
sudo apt-get "${apt_options[@]}" install -y "${packages[@]}"
