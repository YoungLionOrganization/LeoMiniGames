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
sudo apt-get "${apt_options[@]}" install -y patchelf perl make
