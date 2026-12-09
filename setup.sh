#!/bin/bash
# Create the ESPHome virtualenv, fetch the UI library submodule and enable the
# pre-commit secrets check.
set -e
cd "$(dirname "$0")"
git submodule update --init
# Pre-commit check: refuses commits with secrets or private IP addresses
git config core.hooksPath .githooks
python3 -m venv ~/esphome-venv
source ~/esphome-venv/bin/activate
pip install --upgrade pip
pip install "esphome==2026.10.2"
