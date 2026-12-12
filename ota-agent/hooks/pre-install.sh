#!/usr/bin/env bash
# Runs before an update is unpacked. A non-zero exit aborts the update with nothing changed.
# The agent sets OTA_COMPONENT, OTA_VERSION, OTA_SLOT and OTA_SLOT_DIR.
set -euo pipefail

echo "pre-install  bash ${BASH_VERSION}: preparing slot ${OTA_SLOT} for ${OTA_COMPONENT} ${OTA_VERSION}"

# A real hook stops the service that is about to be replaced and checks free space.
# This one only says so.
echo "pre-install  would stop ${OTA_COMPONENT} and check free space (mock)"
