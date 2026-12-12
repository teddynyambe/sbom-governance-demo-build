#!/usr/bin/env bash
# The health check. Runs after an update is unpacked into the inactive slot. A non-zero exit
# means the new slot is not made active, so the vehicle keeps running what it ran before.
# The agent sets OTA_COMPONENT, OTA_VERSION, OTA_SLOT and OTA_SLOT_DIR.
set -euo pipefail

installed=$(cat "${OTA_SLOT_DIR}/VERSION" 2>/dev/null || echo missing)
if [[ "${installed}" != "${OTA_VERSION}" ]]; then
    echo "post-install unpacked version is '${installed}', expected '${OTA_VERSION}'" >&2
    exit 1
fi

# For demonstrations: OTA_FAIL_HEALTHCHECK=1 makes the check fail, to show the rollback.
if [[ "${OTA_FAIL_HEALTHCHECK:-0}" == "1" ]]; then
    echo "post-install health check failed (forced with OTA_FAIL_HEALTHCHECK=1)" >&2
    exit 1
fi

echo "post-install bash ${BASH_VERSION}: ${OTA_COMPONENT} ${OTA_VERSION} in slot ${OTA_SLOT} is healthy"
